---
title: "How Many Traces? Success Rate, Guessing Entropy, Key Rank and the Mangard Formula"
slug: "success-rate-key-rank-and-trace-counts"
date: "2026-12-24"
updated: "2026-12-24"
description: "A side-channel attack succeeds or fails at random, so its strength is measured over many repeated attacks. This chapter defines success rate, guessing entropy and key rank, derives Mangard's formula for the number of traces, checks it against 1000 simulated attacks and estimates the rank of a full AES key with histograms."
tags: [hardware-security, side-channels, power-analysis, success-rate, guessing-entropy, key-rank, trace-count]
series: "hardware-security"
series_order: 111
teaches: [hws-success-rate, hws-guessing-entropy, hws-key-rank-estimation, hws-trace-count-formula]
mentions: [hws-cpa, hws-snr]
prerequisites: [correlation-power-analysis]
merged_from: []
---

In the [correlation power analysis chapter](/correlation-power-analysis#noise-floor), one campaign of simulated traces ranked the true key byte first from 265 traces on. A second campaign with a different random seed would have crossed over at a different count, because the plaintexts and the noise are random. An evaluator who wants to say how strong an attack is, or how much a countermeasure helps, needs numbers that describe the attack as a random experiment over many runs.

This chapter defines those numbers. The success rate is the probability that the attack puts the true key first. The guessing entropy is the average position of the true key in the attacker's sorted list of guesses. The key rank extends the position to a full 128-bit key, where the list is far too long to write down and has to be estimated. Between these, the chapter derives Mangard's formula, which predicts the number of traces from the correlation of the correct key, and compares it with 1000 simulated attacks.

All traces here are simulated with the leakage model of the previous chapter: the sample at the leaking moment is $\mathrm{HW}(S(p \oplus k))$ plus Gaussian noise with standard deviation $\sigma = 4$, so the [signal-to-noise ratio](/side-channel-fundamentals#snr) is $2/16$ and the correct key correlates with the traces at $\rho = 1/3$. No real device is measured.

**Prerequisites:** [Correlation power analysis](/correlation-power-analysis) for the attack being measured, and in particular [how the correct correlation follows from the signal-to-noise ratio](/correlation-power-analysis#theory).

## One attack is one random draw {#one-attack}

An attack takes $N$ traces and returns a score for each of the 256 guesses of a key byte; for CPA the score is the absolute correlation $|r|$. Sorting the guesses by score, best first, gives a list. The **rank** of the true key is its position in that list: rank 1 means the attack found the key, rank 5 means four wrong guesses scored higher. Written as a formula,

$$
\mathrm{rank} = 1 + \#\{\, g : \mathrm{score}(g) > \mathrm{score}(k) \,\} .
$$

With continuous noise two scores are equal with probability zero, so ties do not matter here. With discrete scores an evaluator should count ties against the key, which gives the conservative answer.

The program below runs the same attack five times, each with 100 traces and its own fixed seed. It uses a helper module that simulates one sample per trace and computes all 256 correlations; the full module is in the box after the output.

```python title="five_attacks.py"
import numpy as np
from sca import campaign, cpa_scores, ranks

KEY, SIGMA, N = 0x2B, 4.0, 100              # sigma 4 gives rho = 1/3
for seed in range(1, 6):                    # five attacks, five fixed seeds
    rng = np.random.default_rng(seed)
    pts, t = campaign(1, N, KEY, SIGMA, rng)
    r = np.abs(cpa_scores(pts, t, N)[0])
    top = int(np.argmax(r))
    rank = ranks(r[None, :], KEY)[0]
    print(f"attack {seed}: rank of 0x2b {rank:3d}   |r| of 0x2b {r[KEY]:.3f}"
          f"   top guess 0x{top:02x} |r| {r[top]:.3f}")
```

```text id="five-out" output-of="five_attacks"
attack 1: rank of 0x2b   1   |r| of 0x2b 0.413   top guess 0x2b |r| 0.413
attack 2: rank of 0x2b   2   |r| of 0x2b 0.291   top guess 0xba |r| 0.300
attack 3: rank of 0x2b   1   |r| of 0x2b 0.303   top guess 0x2b |r| 0.303
attack 4: rank of 0x2b   5   |r| of 0x2b 0.225   top guess 0x4d |r| 0.267
attack 5: rank of 0x2b   1   |r| of 0x2b 0.411   top guess 0x2b |r| 0.411
```

<details><summary>Full program</summary>

```python title="sca.py" id="sca-full"
"""AES S-box, Hamming weights and many repeated CPA attacks on simulated one-sample traces (numpy)."""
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
G = np.arange(256)
M = HW[SBOX[G[None, :] ^ G[:, None]]].astype(float)  # M[g, p]: weight predicted by guess g for byte p


def campaign(R, n, key, sigma, rng):
    """R independent campaigns of n traces; each trace is HW(S(p ^ key)) plus Gaussian noise."""
    pts = rng.integers(0, 256, (R, n))
    return pts, HW[SBOX[pts ^ key]] + rng.normal(0.0, sigma, (R, n))


def sums(pts, t, n):
    """Per campaign and plaintext value: trace count and sum of samples (first n traces)."""
    R = pts.shape[0]
    idx = (np.arange(R)[:, None] * 256 + pts[:, :n]).ravel()
    c = np.bincount(idx, minlength=R * 256).reshape(R, 256)
    s = np.bincount(idx, weights=t[:, :n].ravel(), minlength=R * 256).reshape(R, 256)
    return c, s


def cpa_scores(pts, t, n):
    """Pearson r of every guess with the first n traces of every campaign (R x 256)."""
    c, s = sums(pts, t, n)
    st, stt = t[:, :n].sum(axis=1)[:, None], (t[:, :n] ** 2).sum(axis=1)[:, None]
    sh, shh, sht = c @ M.T, c @ (M ** 2).T, s @ M.T
    with np.errstate(invalid="ignore", divide="ignore"):   # a guess that predicts one weight for all n traces
        r = (sht - sh * st / n) / np.sqrt((shh - sh ** 2 / n) * (stt - st ** 2 / n))
    return np.nan_to_num(r)                                 # ... has no correlation: score 0


def ranks(scores, key):
    """Rank of the true key in each row: 1 + the number of guesses with a larger |r|."""
    a = np.abs(scores)
    return 1 + (a > a[:, [key]]).sum(axis=1)
```

</details>

The module does not loop over traces. A guess's prediction depends only on the plaintext byte, so the sums that Pearson's formula needs can be collected per plaintext value first: for guess $g$, $\sum h\,t$ is the sum over the 256 byte values $p$ of $\mathrm{HW}(S(p \oplus g))$ times the sum of the samples whose plaintext was $p$. This turns 1000 attacks into a few matrix products.

Three of the five attacks found the key and two did not, although all five attacked the same device with the same number of traces. Figure 1 shows the sorted list of attack 4. The true key sits at rank 5, and the four guesses above it are wrong guesses whose chance correlation happened to come out higher.

![Horizontal bars for the eight best of 256 key guesses of one simulated CPA attack with 100 traces, longest first: 0x4d at 0.267, 0xfd at 0.263, 0x7e at 0.263, 0x79 at 0.229, then the true key 0x2b in red at 0.225, then 0xc5, 0xf5 and 0x13 between 0.206 and 0.213.](figures/rank-list.svg)

*Figure 1. One attack's guesses sorted by score. The true key's position in this list is its rank.*

The rank is therefore a random variable, and "this attack needs 100 traces" has no meaning until it says how often. The metrics in the rest of the chapter are properties of the distribution of the rank, estimated by repeating the attack many times on fresh traces.

## Success rate {#success-rate}

Standaert, Malkin and Yung proposed in 2009 (EUROCRYPT) a framework for comparing side-channel attacks that separates how much an implementation leaks from how well an adversary exploits it. For the adversary it uses two security metrics. The first is the success rate.

> [!DEFINITION] Success rate
> For an attack with $N$ traces, the success rate of order $o$ is the probability that the true key is among the $o$ best-scored guesses:
> $$
> \mathrm{SR}_o(N) = \Pr[\,\mathrm{rank} \le o\,] .
> $$
> Without an order, "success rate" means order 1: the probability that the attack puts the true key first.

A higher order measures an attacker who will test a few candidates by brute force afterwards. An attacker who can afford to try the top 4 values of a byte succeeds whenever the rank is at most 4.

**Estimating it.** The probability is estimated by running $R$ independent attacks and counting. Suppose 10 attacks give the ranks

$$
1,\ 1,\ 2,\ 1,\ 5,\ 1,\ 1,\ 3,\ 1,\ 1 .
$$

Seven ranks are 1, so $\widehat{\mathrm{SR}}_1 = 7/10 = 0.7$. Nine are at most 3, so $\widehat{\mathrm{SR}}_3 = 0.9$, and all ten are at most 5, so $\widehat{\mathrm{SR}}_5 = 1$.

Each attack is a success or a failure, so the count of successes is binomial and the estimate has standard error

$$
\sqrt{\frac{\mathrm{SR}\,(1 - \mathrm{SR})}{R}} .
$$

Ten attacks are far too few: at $\mathrm{SR} = 0.7$ the standard error is about 0.145. With $R = 1000$ and $\mathrm{SR} = 0.624$ it is about 0.0153, so a 95% interval is the estimate plus or minus about 0.030. An evaluation report that gives a success rate should give $R$ with it.

The program runs 1000 independent attacks, each with its own 500 traces, and measures each attack after its first $N$ traces for ten values of $N$. It prints the success rate of orders 1, 4 and 16, and two summaries of the rank used in the next section.

```python title="sr_ge.py"
import numpy as np
from sca import campaign, cpa_scores, ranks

rng = np.random.default_rng(2026)           # fixed seed
R, KEY, SIGMA = 1000, 0x2B, 4.0             # 1000 independent attacks, rho = 1/3
pts, t = campaign(R, 500, KEY, SIGMA, rng)  # each attack uses the first n of its 500 traces

print("    N    SR1    SR4   SR16      GE  median")
for n in (10, 25, 50, 75, 100, 150, 200, 300, 400, 500):
    rk = ranks(cpa_scores(pts, t, n), KEY)
    print(f"{n:5d} {np.mean(rk == 1):6.3f} {np.mean(rk <= 4):6.3f} {np.mean(rk <= 16):6.3f}"
          f" {rk.mean():7.2f} {np.median(rk):7.1f}")
```

```text id="sr-ge-out" output-of="sr_ge"
    N    SR1    SR4   SR16      GE  median
   10  0.015  0.058  0.178   96.76    83.5
   25  0.075  0.192  0.398   55.46    26.0
   50  0.223  0.450  0.689   23.73     6.0
   75  0.448  0.683  0.858   10.63     2.0
  100  0.624  0.824  0.933    5.16     1.0
  150  0.846  0.951  0.985    1.92     1.0
  200  0.944  0.988  0.997    1.19     1.0
  300  0.994  1.000  1.000    1.01     1.0
  400  1.000  1.000  1.000    1.00     1.0
  500  1.000  1.000  1.000    1.00     1.0
```

At 100 traces the attack puts the key first in 62.4% of attacks, and within the top 4 in 82.4%. The first-order success rate passes 0.9 between 150 and 200 traces and reaches 0.994 at 300. Figure 2 plots the three orders on a finer grid of $N$.

![Fraction of 1000 simulated CPA attacks with the true key within the top 1, 4 and 16 guesses, for N from 10 to 500 traces. All three curves rise from near 0 to 1; the order-16 curve rises first and the order-1 curve last, reaching 0.9 at 170 traces.](figures/sr-curve.svg)

*Figure 2. Success rate against the number of traces for three orders. Each curve is S-shaped, and a higher order shifts it to the left.*

The single campaign of the previous chapter crossed over at 265 traces, close to where the first-order curve here approaches 1. A single campaign is one point drawn from these curves, and the curve is the result worth reporting. In this simulation the attacker also knows the leaking sample. When an attack scans many samples, every extra sample adds 255 more chances for a wrong guess to score high, and the curve moves to the right.

<Quiz id="q1" />

## Guessing entropy {#guessing-entropy}

The success rate answers a yes-or-no question at a fixed order. An attacker who fails at order 1 may still be close: if the key is at rank 2, two trial encryptions with a known plaintext finish the job. The second metric of Standaert, Malkin and Yung measures how much work remains.

> [!DEFINITION] Guessing entropy
> The guessing entropy of an attack with $N$ traces is the expected rank of the true key:
> $$
> \mathrm{GE}(N) = \mathbb{E}[\,\mathrm{rank}\,] .
> $$
> It is the average number of candidates the attacker tests, in score order, before reaching the true key.

The name comes from Massey, who in 1994 defined the guessing entropy of a random variable $X$ as the expected number of guesses an optimal guesser needs: if the values have probabilities $p_{(1)} \ge p_{(2)} \ge \dots$, the guesser tries them in that order and $G(X) = \sum_i i\,p_{(i)}$. In the side-channel setting the attack's scores take the place of the probabilities.

For the 10 ranks of the last section, the estimate $\widehat{\mathrm{GE}}$ is their average:

$$
\begin{aligned}
&\frac{1+1+2+1+5+1+1+3+1+1}{10}\\
&= \frac{17}{10} = 1.7 .
\end{aligned}
$$

An attack that has learned nothing ranks the key uniformly among 256 positions, so its guessing entropy is $(1 + 256)/2 = 128.5$. The table above starts at 96.76 for 10 traces, already below that, and falls to 5.16 at 100 traces and 1.01 at 300.

**Mean and median.** At 100 traces the median rank is already 1, while the guessing entropy is 5.16. The few attacks that failed badly, with ranks in the tens or hundreds, pull the mean up. Figure 3 shows the two summaries on a logarithmic axis. Guessing entropy is the right measure of the attacker's average cost, but it is sensitive to rare bad runs, so it needs many repetitions to estimate well. Many papers also plot $\log_2 \mathrm{GE}$, which reads as "bits of the key still unknown".

![Average rank of the true key over 1000 simulated attacks (red) and the median rank (grey), on a logarithmic axis from 1 to 128, for N from 10 to 500. The average starts at 97 and falls below 1.05 at 260 traces; the median falls faster and reaches 1 at 90 traces.](figures/ge-curve.svg)

*Figure 3. Guessing entropy and median rank. The mean lags behind the median because a few failed attacks have very large ranks.*

**The two metrics can disagree.** Take attack X, which always ranks the key second, and attack Y, which ranks it first in half of the runs and 200th in the other half. Then

$$
\begin{aligned}
\text{X:}\quad & \mathrm{SR}_1 = 0, & \mathrm{GE} &= 2,\\
\text{Y:}\quad & \mathrm{SR}_1 = 0.5, & \mathrm{GE} &= \tfrac{1 + 200}{2} = 100.5 .
\end{aligned}
$$

By the success rate Y is the better attack, and by the guessing entropy X is far better. Both statements are true; they answer different questions. An attacker with one chance to be right prefers Y, and an attacker who can test candidates prefers X. This is why evaluations report both, or report the whole distribution of the rank.

> [!DEEPER] Going deeper
> **Guessing entropy and Shannon entropy.** Massey showed that guessing entropy and Shannon entropy $H$ are related but different: when $H \ge 2$ bits, $G(X) \ge 2^{H-2} + 1$, while no useful upper bound on $G$ follows from $H$ alone, because one very likely value can give low $H$ while the rest of the distribution keeps $G$ large. For a uniform byte, $H = 8$ bits and $G = 128.5$.
>
> **The information-theoretic metric.** Standaert, Malkin and Yung pair the two security metrics with an information-theoretic one, the mutual information between the key and the leakage, which describes the implementation independently of any particular attack. They show that, for an attacker whose model matches the device, more mutual information goes with a higher success rate, and they also show cases where the link fails, so the information metric is used to compare implementations and the success rate and guessing entropy to measure concrete attacks.

<Quiz id="q2" />

## Mangard's trace-count formula {#formula}

Running 1000 attacks is cheap in simulation and expensive in a lab. Designers also want to know, before building anything, how many traces a countermeasure will force an attacker to collect. In 2004 (CT-RSA) Mangard published a formula that answers this from one number, the correlation $\rho$ of the correct key in the limit of many traces, and used it to compare hardware countermeasures against power analysis by how much they lower $\rho$.

**The tool: Fisher's transformation.** The sample correlation $r$ computed from $N$ traces scatters around $\rho$, but its distribution is skewed and its spread depends on $\rho$ itself. Fisher's $z$-transformation fixes both problems:

$$
z(r) = \tfrac12 \ln\frac{1+r}{1-r} .
$$

For $N$ pairs of jointly Gaussian values, $z(r)$ is close to normally distributed with mean $z(\rho)$ and variance $1/(N - 3)$, whatever $\rho$ is. The 3 in the formula below comes from this variance.

**The derivation.** Model one comparison: the correct key against one wrong key whose true correlation is 0. Treat the two estimates as independent:

$$
\begin{aligned}
z_c &\sim \mathcal{N}\big(z(\rho),\ \tfrac{1}{N-3}\big),\\
z_w &\sim \mathcal{N}\big(0,\ \tfrac{1}{N-3}\big).
\end{aligned}
$$

The correct key wins when $D = z_c - z_w > 0$. The difference is normal with mean $z(\rho)$ and variance $2/(N-3)$, so

$$
\Pr[D > 0] = \Phi\!\left( z(\rho)\sqrt{\frac{N-3}{2}} \right),
$$

where $\Phi$ is the standard normal distribution function. Require this probability to be $1 - \alpha$, and write $z_{1-\alpha}$ for the standard normal quantile with $\Phi(z_{1-\alpha}) = 1 - \alpha$:

$$
z(\rho)\sqrt{\frac{N-3}{2}} = z_{1-\alpha} .
$$

Two different things carry the letter $z$ here: $z(\cdot)$ with an argument is Fisher's transformation, and $z_{1-\alpha}$ with a subscript is a number read from the standard normal table.

Solving for $N$ and substituting $z(\rho)$ gives Mangard's formula.

> [!THEOREM] Mangard's formula
> The number of traces for the correct key, with correlation $\rho$, to score above one uncorrelated wrong key with probability $1 - \alpha$ is
> $$
> N = 3 + \frac{8\, z_{1-\alpha}^2}{\ln^2 \dfrac{1+\rho}{1-\rho}} .
> $$

For small $\rho$, $\ln\frac{1+\rho}{1-\rho} = 2\rho + \tfrac23\rho^3 + \dots \approx 2\rho$, so

$$
N \approx 3 + \frac{2\, z_{1-\alpha}^2}{\rho^2} .
$$

At $\alpha = 0.0001$ the quantile is 3.719, $2 z_{1-\alpha}^2$ is about 27.7, and the formula becomes the rule of thumb $N \approx 28/\rho^2$. It restates the [$1/\rho^2$ law of the previous chapter](/correlation-power-analysis#noise-floor) with a stated confidence.

**Worked example.** For the simulated device, $\rho = 1/3$, and the logarithm is friendly:

$$
\frac{1 + 1/3}{1 - 1/3} = \frac{4/3}{2/3} = 2, \qquad \ln^2 2 \approx 0.4805 .
$$

At 99% confidence, $z_{0.99} = 2.326$ and $z_{0.99}^2 = 5.412$, so

$$
N = 3 + \frac{8 \times 5.412}{0.4805} = 3 + 90.1 = 93.1,
$$

which rounds up to 94 traces. At 99.99% the same steps give 234. The rule of thumb gives 252 here, because $\rho = 1/3$ is not small enough for $\ln 2 \approx 2/3$ to be accurate.

### Which quantile, and against how many keys {#quantile}

The formula is simple, but two choices hide in $z_{1-\alpha}$, and published uses of it differ in both.

**One-sided or two-sided.** The event "the correct key scores higher than the wrong key" is one-sided, so the matching quantile is the one-sided $z_{1-\alpha}$: 2.326 for 99% and 3.719 for 99.99%. Some tables list two-sided critical values, 2.576 and 3.891, under the same confidence labels. Using them overstates the traces by the squared ratio of the two quantiles, about 9.4% at 99.99%. Tables that write $z_\alpha$ for the upper-tail point mean the same number as $z_{1-\alpha}$ here.

**One wrong key or all of them.** The formula's $1 - \alpha$ is the probability of beating one wrong key. A byte attack has 255 wrong keys, and the attack succeeds only if the correct key beats all of them. If each wrong key wins with probability $\alpha$, the union bound says all 255 lose with probability at least $1 - 255\,\alpha$. So "99.99% confidence" against one key guarantees only $1 - 255 \times 0.0001 = 0.9745$ against all of them. To ask for 99% against all 255 keys, use $\alpha = 0.01/255$ in the formula, which gives $z_{1-\alpha} = 3.949$.

This counts a wrong key as winning only when its correlation is larger. An attack that ranks by $|r|$, as the programs here do, also loses to a wrong key with a large negative $r$, which doubles each wrong key's chance of winning. The bound then needs $\alpha = 0.01/510$, so $z_{1-\alpha} = 4.112$ and 285 traces for the simulated device. The bound is loose, and the independent-key model of the next section still gives 0.991 at 263 traces.

The program evaluates the formula for both conventions and both readings of $\alpha$.

<details><summary>Full program</summary>

```python title="formula.py"
from math import ceil, log
from statistics import NormalDist

Z = NormalDist().inv_cdf                    # quantile of the standard normal


def n_mangard(rho, z):
    """Traces for the correct key to beat one wrong key (rho 0) with probability Phi(z)."""
    return 3 + 8 * z ** 2 / log((1 + rho) / (1 - rho)) ** 2


print("confidence  z one-sided  z two-sided")
for conf in (0.9, 0.99, 0.9999):
    print(f"{conf:<10}  {Z(conf):11.3f}  {Z(1 - (1 - conf) / 2):11.3f}")

z99, z9999, z2s = Z(0.99), Z(0.9999), Z(1 - 0.0001 / 2)
zall = Z(1 - 0.01 / 255)                    # 99% against all 255 wrong keys (union bound)
print(f"z for 99% against 255 wrong keys: {zall:.3f}")
print("  rho   N 99%  N 99.99%  N 99.99% two-sided  28/rho^2  N 99% all keys")
for rho in (1 / 3, 0.2, 0.1, 0.05):
    print(f"{rho:5.3f} {ceil(n_mangard(rho, z99)):7d} {ceil(n_mangard(rho, z9999)):9d}"
          f" {ceil(n_mangard(rho, z2s)):19d} {28 / rho ** 2:9.0f} {ceil(n_mangard(rho, zall)):15d}")
```

</details>

```text id="formula-out" output-of="formula"
confidence  z one-sided  z two-sided
0.9               1.282        1.645
0.99              2.326        2.576
0.9999            3.719        3.891
z for 99% against 255 wrong keys: 3.949
  rho   N 99%  N 99.99%  N 99.99% two-sided  28/rho^2  N 99% all keys
0.333      94       234                 256       252             263
0.200     267       677                 740       700             762
0.100    1079      2751                3011      2800            3102
0.050    4326     11050               12093     11200           12459
```

For $\rho = 0.1$ at 99.99% the one-sided formula gives 2751 traces, the two-sided quantile gives 3011, and the rule of thumb gives 2800. For the simulated device, 99% against all 255 keys needs 263 traces, compared with 94 against one key. The two readings of the same formula differ by almost a factor of three, so a report that quotes "the Mangard formula at 99%" should say which one it used.

<Quiz id="q3" />

## The formula against 1000 attacks {#formula-vs-simulation}

The derivation made three simplifications: Fisher's normal approximation, wrong keys with correlation exactly 0, and independent estimates for the correct and wrong keys. The 1000 simulated attacks test all three. The program computes, for each $N$:

- the formula's probability of beating one wrong key, $\Phi\big(z(\rho)\sqrt{(N-3)/2}\big)$, and the simulated fraction of (attack, wrong key) pairs where the correct key's $r$ is larger;
- a model of the first-order success rate, which treats the 255 wrong keys as independent with correlation 0 and ranks by $|r|$, and the simulated success rate.

The model follows from the same distributions. Write $u = z_c\sqrt{N-3}$ for the correct key's statistic. A wrong key's $|z_w|\sqrt{N-3}$ stays below $u$ with probability $2\Phi(u) - 1$, so

$$
\begin{aligned}
\mathrm{SR}_1(N) &\approx \mathbb{E}\Big[\big(2\Phi(u) - 1\big)^{255}\Big],\\
u &\sim \mathcal{N}\big(z(\rho)\sqrt{N-3},\ 1\big).
\end{aligned}
$$

<details><summary>Full program</summary>

```python title="formula_vs_sim.py"
import numpy as np
from statistics import NormalDist
from sca import campaign, cpa_scores, ranks

Phi = np.vectorize(NormalDist().cdf)
rng = np.random.default_rng(2026)           # the same 1000 attacks as before
R, KEY, SIGMA, RHO = 1000, 0x2B, 4.0, 1 / 3
pts, t = campaign(R, 500, KEY, SIGMA, rng)
zr = np.arctanh(RHO)                        # Fisher z of the correct key: ln(2)/2
d = np.linspace(-10, 10, 4001)              # grid for the expectation over the correct key's z


def model_sr(n):
    """Correct key against 255 independent wrong keys of correlation 0, ranked by |r|."""
    u = zr * np.sqrt(n - 3) + d             # the correct key's z, in units of its spread
    w = np.exp(-d ** 2 / 2) / np.sqrt(2 * np.pi)
    return float(np.sum(w * np.clip(2 * Phi(u) - 1, 0, 1) ** 255) * (d[1] - d[0]))


print("    N  pair formula  pair sim  SR1 model  SR1 sim")
for n in (10, 25, 50, 75, 100, 150, 200, 300):
    r = cpa_scores(pts, t, n)
    pair_sim = np.mean(np.delete(r[:, [KEY]] > r, KEY, axis=1))
    pair_formula = Phi(zr * np.sqrt((n - 3) / 2))
    sr_sim = np.mean(ranks(r, KEY) == 1)
    print(f"{n:5d} {pair_formula:13.4f} {pair_sim:9.4f} {model_sr(n):10.3f} {sr_sim:8.3f}")
```

</details>

```text id="fvs-out" output-of="formula_vs_sim"
    N  pair formula  pair sim  SR1 model  SR1 sim
   10        0.7416    0.7507      0.022    0.015
   25        0.8748    0.8776      0.091    0.075
   50        0.9535    0.9514      0.267    0.223
   75        0.9812    0.9804      0.464    0.448
  100        0.9921    0.9917      0.638    0.624
  150        0.9985    0.9981      0.862    0.846
  200        0.9997    0.9996      0.955    0.944
  300        1.0000    1.0000      0.997    0.994
```

The pairwise formula agrees with the simulation to within 0.01 at every $N$, even at 10 traces where the normal approximation is at its weakest. The success-rate model sits a little above the simulation, by at most 0.044, at 50 traces. Figure 4 shows both comparisons.

![For N from 10 to 300: the probability that the true key beats one wrong key, from the formula (blue line) and from the simulation (blue dots), and the probability that it beats all 255, from the model (red line) and the simulation (red dots). The blue curve is above 0.75 everywhere and near 1 from 100 traces; the red curve is S-shaped. Dashed lines mark 94 and 263 traces.](figures/formula-vs-sim.svg)

*Figure 4. Mangard's pairwise model (blue) and its extension to all 255 wrong keys (red) against 1000 simulated attacks.*

Three lessons follow from the picture.

1. **The formula's $N$ for one wrong key is far from enough for the whole byte.** At 94 traces, where the formula promises 99% against one wrong key, the simulated success rate lies between the 0.448 it reaches at 75 traces and the 0.624 at 100. At the 263 traces of the all-keys reading, the simulation succeeds in between 0.985 and 0.986 of the attacks (at 260 and 270 traces), a little below the 0.991 of the independent-key model; lesson 2 explains the gap.
2. **The model is slightly optimistic.** The simulated success rate is below the model because the wrong keys are not uncorrelated: through the S-box, each wrong guess's prediction correlates a little with the correct one, so its expected $r$ is a small fraction of $\rho$ instead of 0 (the [ghost correlation](/correlation-power-analysis#noise-floor) of the previous chapter). The effect is small here because the AES S-box makes these correlations small. For a target without a nonlinear step, such as the key addition $p \oplus k$, it is large.
3. **The input $\rho$ must be right.** Every prediction depends on $\rho$ through $1/\rho^2$. A $\rho$ that is 10% too high or too low moves $N$ by between 17% and 23%. Labs estimate $\rho$ on a device where the key is known, with many more traces than the attack itself needs.

> [!DEEPER] Going deeper
> **Exact success rates.** Rivain (SAC 2008) computed the success rate of correlation and likelihood attacks without assuming independent wrong keys. For each wrong key the attack statistic is a difference between the correct key's score and that key's score; for a large number of traces the 255 differences are jointly Gaussian with a mean vector and covariance matrix that follow from the leakage model and the S-box. The success rate is the probability that all 255 differences are positive, a multivariate normal probability that can be evaluated numerically. It reproduces simulated curves closely and shows exactly how the S-box's ghost correlations lower the success rate.
>
> **Beyond Gaussian noise.** Fisher's variance $1/(N-3)$ assumes jointly Gaussian variables. A Hamming weight takes only nine values, but with $\sigma = 4$ the noise dominates and the approximation holds, as the table shows. With little noise or with heavy-tailed noise, such as occasional glitches in a measurement, the simulation is the reliable tool and the formula only a guide.

<Quiz id="q4" />

## The rank of a full key {#full-key-rank}

AES-128 has 16 key bytes, and a CPA attack recovers them one at a time: each byte has its own target $S(p_i \oplus k_i)$ and its own 256 guesses. This divide-and-conquer step is what makes the attack practical, since 16 searches over 256 values replace one search over $2^{128}$.

**Full-key success rate.** If every byte succeeds independently with probability $\mathrm{SR}_1$, the whole key comes out first with probability $\mathrm{SR}_1^{16}$. A byte success rate of 0.9 gives only $0.9^{16} \approx 0.185$ for the full key. That number is too pessimistic, because an attacker who misses one byte at rank 2 can simply try the second candidate for that byte.

**Full-key rank.** The right measure is the rank of the full key among all $2^{128}$ keys, sorted by a score that combines the 16 byte scores. For this the byte scores must be probabilities, or log-probabilities that add. If $\log_2 P_i(g)$ is the log-probability of value $g$ for byte $i$, a full key $K = (g_1, \dots, g_{16})$ scores

$$
\mathrm{score}(K) = \sum_{i=1}^{16} \log_2 P_i(g_i) ,
$$

and its rank is the number of full keys whose score is at least that of the true key. CPA correlations are not probabilities, so full-key work uses an attack that produces them, such as a [template attack](/template-and-profiled-attacks) with a profiled model of the device. The simulation below gives the attacker the exact leakage model: for byte $i$ it computes the Gaussian log-likelihood $-\sum (t - \mathrm{HW}(S(p \oplus g)))^2 / 2\sigma^2$ of each guess and normalises it to a log-probability.

**Enumeration.** When the rank is small enough, the attacker can list the keys in decreasing score and test each one with a known plaintext and ciphertext pair. Key enumeration algorithms produce this list without sorting all $2^{128}$ keys. A rank of $2^{40}$ means about $1.1 \times 10^{12}$ trial encryptions. Where a rank becomes affordable depends on the attacker's budget, which is why evaluators report the rank itself rather than a yes or no.

**Estimation.** Above any enumeration budget the rank can no longer be counted by listing keys, but it can still be estimated. Veyrat-Charvillon, Gérard and Standaert gave the first such algorithm in 2013 (EUROCRYPT), and Glowacz, Grosso, Poussier, Schüth and Standaert gave a simpler and faster one in 2015 (FSE), which the next section works through.

### Rank estimation with histograms {#rank-estimation}

The idea of Glowacz and his coauthors is to replace each byte's 256 scores by a histogram with a common bin width $w$ and then to combine the histograms. If byte A has $a_j$ values in bin $j$ and byte B has $b_l$ values in bin $l$, the number of pairs whose bins add up to $J$ is

$$
c_J = \sum_{j + l = J} a_j\, b_l ,
$$

which is the rule for multiplying two polynomials. Multiplying all 16 histograms gives the number of full keys in each bin of the summed score, with about a thousand bins per byte instead of $2^{128}$ keys.

**A toy example.** Take two subkeys with four values each and these scores (log-probabilities in bits), with the true key $(a_1, b_2)$:

| value | subkey A | subkey B |
|---|---|---|
| 0 | $-0.5$ | $-0.8$ |
| 1 | $-1.4$ | $-2.9$ |
| 2 | $-2.7$ | $-1.7$ |
| 3 | $-3.1$ | $-3.6$ |

The true key scores $-1.4 + (-1.7) = -3.1$. Counting directly, three keys score higher: $(a_0, b_0)$ with $-1.3$, $(a_0, b_2)$ with $-2.2$ and $(a_1, b_0)$ with $-2.2$. So the exact rank is 4.

Now use bins of width 1, each counted from the subkey's lowest score. Subkey A's values fall in bins 2, 1, 0, 0 and subkey B's in bins 2, 0, 1, 0, so both histograms are $(2, 1, 1)$ for bins 0, 1, 2. Their product is

$$
(2, 1, 1) * (2, 1, 1) = (4, 4, 5, 2, 1) ,
$$

the counts of the 16 keys in bin sums 0 to 4. The true key's bins are 1 and 1, so it sits in bin sum $J^* = 2$.

Each subkey's score lies somewhere inside its bin, less than one bin width above the bin's lower edge. With $d$ subkeys, a key's score is therefore known only to within $d$ bins. A key whose bin sum is at least $J^* + d$ surely scores above the true key, and a key whose bin sum is at most $J^* - d$ surely scores below it. Everything in between is uncertain. With $d = 2$:

$$
\begin{aligned}
\text{lower bound} &= 1 + c_4 = 2,\\
\text{upper bound} &= c_1 + c_2 + c_3 + c_4 = 12 .
\end{aligned}
$$

The exact rank 4 lies between them, as Figure 5 shows. Halving the bin width to 0.5 tightens the bounds to 4 and 8. Finer bins give tighter bounds at the cost of longer histograms.

![Top: histograms of the scores of two subkeys A and B with four values each, in bins of width 1. Both have 2 values in bin 0, 1 in bin 1 and 1 in bin 2. Bottom: the 16 combined keys grouped by the sum of their bins: 4, 4, 5, 2 and 1 keys in bins 0 to 4. The true key falls in bin 2; bin 4 is surely above it, bin 0 surely below, bins 1 to 3 uncertain, so the rank lies between 2 and 12, and the exact rank is 4.](figures/hist-conv.svg)

*Figure 5. Rank bounds from two histograms. Multiplying the histograms counts every combination of bins.*

The same steps in code, for any number of bytes:

```python id="rank-core"
def rank_bounds(logp, key, width):
    """Bounds on the full-key rank: one histogram per byte, multiplied as polynomials."""
    hist, jstar = np.ones(1), 0
    for row, k in zip(logp, key):
        j = np.floor((row - row.min()) / width).astype(int)    # bin of every byte value
        hist = np.convolve(hist, np.bincount(j))               # all combinations of bins
        jstar += j[k]                                          # bin sum of the true key
    d = len(key)                                               # each byte is off by under one bin
    lower = 1 + hist[jstar + d:].sum()                         # keys surely above the true key
    upper = hist[max(jstar - d + 1, 0):].sum()                 # keys possibly above, and the key
    return lower, upper
```

The program attacks all 16 bytes of the FIPS 197 example key with simulated traces, one leaking sample per byte, and divides the widest byte's range of scores into 1024 bins of equal width. It first checks the bounds against the exact rank over the first 4 bytes, where the $2^{32}$ keys can still be counted, by sorting the sums of pairs. Then it estimates the rank of the full key as $N$ grows.

<details><summary>Full program</summary>

```python title="rank_est.py"
import numpy as np
from sca import SBOX, HW, M, sums

KEY = np.array([0x2B, 0x7E, 0x15, 0x16, 0x28, 0xAE, 0xD2, 0xA6,
                0xAB, 0xF7, 0x15, 0x88, 0x09, 0xCF, 0x4F, 0x3C])   # FIPS 197 example key
SIGMA, BINS = 4.0, 1024


def log2_probs(pts, t, n):
    """Gaussian log-likelihood of every guess for every byte, normalised to log2 probabilities."""
    c, s = sums(pts, t, n)
    ll = -(c @ (M ** 2).T - 2 * s @ M.T) / (2 * SIGMA ** 2)      # the same up to a constant
    ll -= ll.max(axis=1, keepdims=True)
    return (ll - np.log(np.exp(ll).sum(axis=1, keepdims=True))) / np.log(2)


def rank_bounds(logp, key, width):
    """Bounds on the full-key rank: one histogram per byte, multiplied as polynomials."""
    hist, jstar = np.ones(1), 0
    for row, k in zip(logp, key):
        j = np.floor((row - row.min()) / width).astype(int)    # bin of every byte value
        hist = np.convolve(hist, np.bincount(j))               # all combinations of bins
        jstar += j[k]                                          # bin sum of the true key
    d = len(key)                                               # each byte is off by under one bin
    lower = 1 + hist[jstar + d:].sum()                         # keys surely above the true key
    upper = hist[max(jstar - d + 1, 0):].sum()                 # keys possibly above, and the key
    return lower, upper


def exact_rank4(logp, key):
    """Exact rank over the first 4 bytes (2^32 keys): sort pair sums, count with a search."""
    a = (logp[0][:, None] + logp[1][None, :]).ravel()
    b = np.sort((logp[2][:, None] + logp[3][None, :]).ravel())
    target = (logp[0][key[0]] + logp[1][key[1]]) + (logp[2][key[2]] + logp[3][key[3]])
    return int((len(b) - np.searchsorted(b, target - a, side="left")).sum())


rng = np.random.default_rng(2028)                              # fixed seed
pts = rng.integers(0, 256, (16, 400))                          # byte i of 400 plaintexts
t = HW[SBOX[pts ^ KEY[:, None]]] + rng.normal(0.0, SIGMA, (16, 400))

for n in (10, 20, 40):
    lp = log2_probs(pts, t, n)[:4]
    w = (lp.max(axis=1) - lp.min(axis=1)).max() / BINS
    lo, hi = rank_bounds(lp, KEY[:4], w)
    print(f"4 bytes, N = {n:3d}: exact rank {exact_rank4(lp, KEY[:4]):12d}"
          f"   bounds {lo:14.0f} to {hi:14.0f}")

print("    N  bytes at rank 1  log2 rank lower  upper")
for n in (5, 10, 20, 30, 40, 60, 80, 100, 150, 200, 300, 400):
    lp = log2_probs(pts, t, n)
    byte_rank1 = int(sum(lp[i].argmax() == KEY[i] for i in range(16)))
    w = (lp.max(axis=1) - lp.min(axis=1)).max() / BINS
    lo, hi = rank_bounds(lp, KEY, w)
    print(f"{n:5d} {byte_rank1:16d} {np.log2(lo):16.1f} {np.log2(hi):6.1f}")
```

</details>

```text id="rank-out" output-of="rank_est"
4 bytes, N =  10: exact rank    136547110   bounds      132069122 to      140628210
4 bytes, N =  20: exact rank     40428029   bounds       38897581 to       42088902
4 bytes, N =  40: exact rank       954034   bounds         904636 to         996319
    N  bytes at rank 1  log2 rank lower  upper
    5                1            118.5  118.8
   10                0            106.8  107.4
   20                2             96.6   97.3
   30                3             86.7   87.5
   40                3             69.8   70.7
   60                9             43.7   44.8
   80               13             20.2   21.8
  100               14              8.3   10.4
  150               15              1.0    1.6
  200               15              0.0    2.0
  300               16              0.0    0.0
  400               16              0.0    0.0
```

The exact 4-byte ranks fall inside the bounds every time, and the two bounds differ by less than 10%. For the full key the two bounds in the table are never more than about 2 bits apart, which is close enough to compare the rank with any enumeration budget. The rank falls from about $2^{118.5}$ with 5 traces per byte, barely below the $2^{128}$ of no information, to below $2^{40}$ between 60 and 80 traces. At 150 traces, 15 of the 16 bytes are first, so the attack has not found the key in the success-rate sense, yet the full key's rank is between 2 and 3 and the attacker needs at most three trial encryptions. Figure 6 shows the bounds for every fifth trace count.

![Lower and upper bounds on log2 of the rank of the full AES-128 key, estimated with histograms, for N from 5 to 400 simulated traces per key byte. The band starts between 2 to the 118.5 and 2 to the 118.8 at 5 traces, falls steadily, and is exactly rank 1 from 265 traces. A dashed line marks 2 to the 40.](figures/full-rank.svg)

*Figure 6. Bounds on the full-key rank against the number of traces. The band is so narrow that it looks like a line for most of the range.*

<Quiz id="q5" />

## Using the metrics to judge a countermeasure {#evaluation}

The reason for all of these numbers is defence. Mangard's paper used the formula to compare hardware countermeasures by how far they push $N$, and the same reasoning is how countermeasures are evaluated today.

**Countermeasures act on $\rho$.** Since $N$ grows as $1/\rho^2$, a countermeasure is worth the square of the factor by which it lowers the correct key's correlation. A noise generator that raises the noise from $\sigma = 4$ to $\sigma = 8$ lowers the SNR from $2/16$ to $2/64$ and the correlation from $1/3$ to $1/\sqrt{33} \approx 0.174$. The formula at 99% against one key goes from 94 to 353 traces, about 3.8 times as many. The noise generator costs area and power, and it buys less than a factor of four. [Hiding countermeasures](/hiding-countermeasures#shuffling) and [masking](/masking-in-software#second-order) aim for much larger factors.

**What a good evaluation reports.**

- The success rate curve with the number of repeated attacks and confidence intervals, for the strongest attack the evaluator can mount, which is usually a profiled one.
- The guessing entropy, or the full-key rank against $N$, so that a reader with any enumeration budget can read off the traces needed.
- The number of traces at which the evaluator stopped. A result such as "no success up to $10^6$ traces" is a measurement of the attacks that were tried, and it does not show that the device is secure.
- The value of $\rho$ or SNR measured on the device, which lets readers apply the formula to other confidence levels.

**Common mistakes.** The most frequent is to quote one campaign as "the" number of traces, although it is one sample of a random variable. Others are estimating a success rate from 10 or 20 repetitions, using the pairwise formula as if it covered all 255 wrong keys, and quoting the formula without its quantile or confidence. Reporting only per-byte results also misleads, because the full key's rank is what an attacker faces.

These metrics measure an attack that someone has designed. A leakage the evaluator did not think of can be exploited by an attack the evaluator did not run. A complementary test asks whether the traces depend on the data at all, without choosing an attack or a key guess, and the [next chapter](/leakage-assessment-tvla#fixed-random) builds it from Welch's $t$-test.

<Quiz id="q6" />

## A last exercise {#exercise}

A designer measures $\rho = 0.05$ for the best CPA attack on an unprotected chip. A countermeasure lowers it to $\rho = 0.0125$. Use Mangard's formula with the one-sided quantile.

1. How many traces does the unprotected chip need for the correct key to beat one wrong key with probability 99%?
2. How many does the protected chip need for the same goal, and what is the ratio?
3. How many does the protected chip need for a 99% chance of beating all 255 wrong keys, by the union bound with signed scores (a wrong key wins only with a larger correlation)?

> [!SOLUTION] Show solution
> 1. With $z_{0.99} = 2.326$ and $\ln\frac{1.05}{0.95} = 0.1001$,
> $$
> N = 3 + \frac{8 \times 5.412}{0.1001^2} \approx 4326 .
> $$
> 2. With $\ln\frac{1.0125}{0.9875} = 0.02500$ the count is about 16 times as large, the square of the factor 4 by which $\rho$ fell:
> $$
> N = 3 + \frac{8 \times 5.412}{0.02500^2} \approx 69{,}270 .
> $$
> 3. Replace $\alpha = 0.01$ by $0.01/255$, so $z_{1-\alpha} = 3.949$ and $z_{1-\alpha}^2 = 15.60$:
> $$
> N = 3 + \frac{8 \times 15.60}{0.02500^2} \approx 199{,}600 .
> $$
> The confidence that matters for a byte attack nearly triples the trace count again. An attack that ranks by $|r|$ needs $\alpha = 0.01/510$ instead, which gives about $216{,}400$ traces.

<Quiz id="q7" />

## Sources {#sources}

- Mangard, "Hardware Countermeasures against DPA – A Statistical Analysis of Their Effectiveness", CT-RSA 2004.
- Standaert, Malkin and Yung, "A Unified Framework for the Analysis of Side-Channel Key Recovery Attacks", EUROCRYPT 2009.
- Massey, "Guessing and Entropy", IEEE International Symposium on Information Theory, 1994.
- Rivain, "On the Exact Success Rate of Side Channel Analysis in the Gaussian Model", Selected Areas in Cryptography (SAC 2008).
- Veyrat-Charvillon, Gérard and Standaert, "Security Evaluations beyond Computing Power", EUROCRYPT 2013.
- Glowacz, Grosso, Poussier, Schüth and Standaert, "Simpler and More Efficient Rank Estimation for Side-Channel Security Assessment", FSE 2015.
- Mangard, Oswald and Popp, *Power Analysis Attacks: Revealing the Secrets of Smart Cards*, Springer, 2007.
