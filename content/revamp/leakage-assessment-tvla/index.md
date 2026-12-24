---
title: "Leakage Assessment: TVLA, Fixed-vs-Random Tests and Their Pitfalls"
slug: "leakage-assessment-tvla"
date: "2026-12-24"
updated: "2026-12-24"
description: "Leakage assessment asks whether a device's power consumption depends on the data it processes at all, without attacking a key. This chapter runs the TVLA fixed-versus-random test on simulated traces, extends it to higher orders for masked designs, and explains what a pass and a fail do and do not show."
tags: [hardware-security, side-channels, power-analysis, tvla, leakage-assessment, welch-t-test, masking, certification]
series: "hardware-security"
series_order: 112
teaches: [hws-tvla, hws-higher-order-tvla, hws-tvla-pitfalls]
mentions: [hws-welch-t-test, hws-fixed-vs-random-classes]
prerequisites: [success-rate-key-rank-and-trace-counts]
merged_from: []
---

An attack-based evaluation of a protected chip runs [correlation power analysis](/correlation-power-analysis) and its relatives with every leakage model the evaluator can think of, and reports how many traces each needs to [rank the key first](/success-rate-key-rank-and-trace-counts#success-rate). Its result is only as good as the list of attacks tried. A new model or a better attack can break a device that every listed attack failed on, and running dozens of attacks well takes an expert.

Leakage assessment asks a simpler question first: does the power consumption depend on the data at all? It needs no key guess and no leakage model. In 2011, Goodwill, Jun, Jaffe and Rohatgi of Cryptography Research proposed a test of this kind for certifying cryptographic modules, presented at the NIST Non-Invasive Attack Testing Workshop. It became known as Test Vector Leakage Assessment (TVLA), and an international standard for side-channel testing, ISO/IEC 17825, builds on it. This chapter runs the test on simulated traces, extends it to masked implementations with higher-order tests as Schneider and Moradi did at CHES 2015, and collects the ways its results are misread. All traces in the chapter are simulated from a stated leakage model; no device is measured.

**Prerequisites:** [How many traces an attack needs](/success-rate-key-rank-and-trace-counts), and [Welch's t-test with fixed and random input classes](/testing-for-timing-leaks-welch-and-dudect#classes), which this chapter applies at every sample of a power trace.

## Fixed versus random at every sample {#fixed-random}

A timing test compares one number per run. A power trace has thousands of samples, one per moment of the computation, and the device handles a different value at each. TVLA applies [Welch's t statistic](/testing-for-timing-leaks-welch-and-dudect#welch) to every sample separately. With $\bar x_F$, $s_F^2$ and $n_F$ the mean, sample variance and count of the fixed-input traces at sample $j$, and the same with $R$ for the random-input traces,

$$
t_j = \frac{\bar x_{F,j} - \bar x_{R,j}}{\sqrt{s_{F,j}^2/n_F + s_{R,j}^2/n_R}} ,
$$

and the result is a **t-trace**, one value of $t$ per sample. The two classes are the [fixed-versus-random split](/testing-for-timing-leaks-welch-and-dudect#classes): every fixed trace encrypts one constant plaintext, every random trace a fresh uniformly random one, and the key stays the same throughout.

Why does this split expose leaks? Take the [Hamming-weight model](/why-power-leaks#hw-hd), in which a sample that handles a byte $v$ draws power $\mathrm{HW}(v)$ plus Gaussian noise with standard deviation $\sigma$. In the fixed class, $v$ is the same in every trace, so the sample's mean is $\mathrm{HW}(v)$ and its variance is the noise alone, $\sigma^2$. In the random class, $v$ is a uniformly random byte, whose Hamming weight has mean 4 and variance $8 \times \tfrac14 = 2$, so the sample has mean 4 and variance $\sigma^2 + 2$. The class means differ by $\mathrm{HW}(v) - 4$ at every sample where some intermediate value depends on the input. The tester does not need to know which intermediates exist or how they leak, which is why the test is called non-specific.

A small example with friendly numbers shows the scale. At one sample, 2500 fixed traces have mean 10.5 and variance 16, and 2500 random traces have mean 10.0 and variance 18. Then

$$
t = \frac{10.5 - 10.0}{\sqrt{16/2500 + 18/2500}} = \frac{0.5}{0.1166} = 4.29 .
$$

That is below the usual threshold of 4.5, so this sample shows no significant leak at 5000 traces. The gap of 0.5 is real, though, and with four times the traces the standard error halves and $t$ doubles to 8.57. The value of $|t|$ measures how confidently a difference is detected with the traces at hand. It grows as the square root of the number of traces and is not a measure of how large the leak is.

<Quiz id="q1" />

## The TVLA procedure {#procedure}

Goodwill and his co-authors turned the statistic into a procedure that a certification laboratory can run without attack expertise (Figure 1).

![A flow from top to bottom. A device with a fixed key is measured in an interleaved acquisition, where a coin picks a fixed (F) or a random (R) input for each trace, shown as a strip of squares. The traces form two independent data sets, each with fixed and random traces. Welch's t is computed at every sample in each set. The device fails if |t| exceeds 4.5 at the same sample with the same sign in both sets.](figures/tvla-procedure.svg)

*Figure 1. The fixed-versus-random procedure: interleaved acquisition, two independent data sets, and a failure only when both sets agree.*

1. **Inputs.** The key is fixed and published. The random inputs come from chaining encryptions: the first input is all zeros and each later input is the previous ciphertext. The sequence looks random to the statistics, yet the tester can recompute every intermediate value of every trace.
2. **The fixed input.** It is not arbitrary. For AES-128 the authors searched for a plaintext such that, in one middle round, some data byte, some byte of data XOR round key, some S-box output byte and some byte of round input XOR round output are all zero. A zero byte has Hamming weight 0, as far from the random average of 4 as a byte can be, so a device that leaks Hamming weights shows a large difference there.
3. **Interleaving.** Fixed and random encryptions are mixed during acquisition, so that slow drifts in temperature or supply voltage affect both classes equally. [A drift that lines up with the classes](/testing-for-timing-leaks-welch-and-dudect#order) produces false failures.
4. **Two data sets.** The traces are split into two independent groups, and the t-trace is computed in each. A device fails only if $t > 4.5$ at the same sample in both groups, or $t < -4.5$ at the same sample in both. The [section on false alarms](#multiple) explains why.
5. **Specific tests.** Besides fixed versus random, the authors split the random traces by single bits of round-$R$ intermediates: 128 bits of the round input XOR output, 128 bits of the S-box outputs and 128 bits of the round output, 384 tests in all, for a middle round $R$ that the tester picks without telling the vendor. With more than 5000 traces, the tester adds byte-value tests on the first two bytes of the round output. For each byte and each of its 256 values, one test compares the traces in which the byte takes that value with all the others. That makes $2 \times 256 = 512$ more tests, 896 in all. Any single failure fails the device.
6. **Budget.** For a moderate security level the authors asked for at least 5000 encryptions and at least three hours of collection, with the whole test done within six hours. The fixed-versus-random verdict counts only samples in the middle third of the AES computation, away from loading the input and unloading the output. The same methodology sets minimum bandwidth, sampling rate and resolution for the measurement setup, which the [measurement chapter](/power-measurement-setups#sampling) explains.

The authors tried the procedure on three AES implementations. An unprotected software AES on a smart card running at 4 MHz failed within 4 minutes of collection, with a largest fixed-versus-random $|t|$ of 74.9. An unprotected AES on an FPGA board running at 24 MHz failed after 50 minutes of collection, with 190. A masked AES on the same FPGA board passed every specific test, with no $|t|$ above 3.94. Its interface did not allow repeated encryptions of one plaintext under one key, so the fixed-versus-random test could not be run on it at all.

<Quiz id="q2" />

## A test on simulated traces {#simulated}

The simulation follows one byte through the start of an unprotected AES. Each trace has 30 samples. Sample 5 loads the plaintext byte $p$, sample 12 computes $p \oplus k$ with the key byte $k = \mathtt{0x2b}$, the first byte of the FIPS 197 example key, and sample 19 computes the S-box output $S(p \oplus k)$. Every other sample handles an unrelated random byte, which stands for the rest of the chip's activity. Each sample is the Hamming weight of its byte plus Gaussian noise with $\sigma = 4$. The model lives in a short module, shown in full below; the test itself takes a few lines.

<details><summary>Full program</summary>

```python title="tvla.py"
"""AES S-box, simulated power traces for leakage assessment, and Welch's t at every sample (numpy)."""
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
KEY = 0x2B                                           # first byte of the FIPS 197 example key
SAMPLES, SIGMA = 30, 4.0                             # samples per trace, noise standard deviation
assert SBOX[0x00] == 0x63 and SBOX[0x53] == 0xED     # two entries of the FIPS 197 table


def welch_t(a, b):
    """Welch's t at every sample; a and b hold one trace per row."""
    va, vb = a.var(axis=0, ddof=1), b.var(axis=0, ddof=1)
    return (a.mean(axis=0) - b.mean(axis=0)) / np.sqrt(va / len(a) + vb / len(b))


def background(n, rng):
    """Activity unrelated to the data: every sample is the HW of a fresh random byte."""
    return HW[rng.integers(0, 256, (n, SAMPLES))].astype(float)


def unprotected(pts, rng):
    """Sample 5 loads p, sample 12 computes p ^ k, sample 19 computes S(p ^ k)."""
    T = background(len(pts), rng)
    T[:, 5], T[:, 12], T[:, 19] = HW[pts], HW[pts ^ KEY], HW[SBOX[pts ^ KEY]]
    return T + rng.normal(0.0, SIGMA, T.shape)


def masked(pts, rng, hardware):
    """S(p ^ k) held as two shares v ^ m and m with a fresh random mask m per trace.
    hardware: both shares switch in the same cycle (sample 19 sees the sum);
    software: the mask at sample 12, the masked value at sample 19."""
    v, m = SBOX[pts ^ KEY], rng.integers(0, 256, len(pts))
    T = background(len(pts), rng)
    if hardware:
        T[:, 19] = HW[v ^ m] + HW[m]
    else:
        T[:, 12], T[:, 19] = HW[m], HW[v ^ m]
    return T + rng.normal(0.0, SIGMA, T.shape)


def acquire(n, fixed, rng, model):
    """n traces in interleaved order: a fair coin picks the fixed or a random input for each."""
    is_fixed = rng.integers(0, 2, n).astype(bool)
    pts = np.where(is_fixed, fixed, rng.integers(0, 256, n))
    return is_fixed, pts, model(pts, rng)
```

</details>

The program collects two data sets of 5000 traces each with the fixed plaintext byte `0x00`, computes both t-traces and applies the two-set rule. It then runs one specific test on the random traces, split by bit 0 of the S-box output.

```python title="fixed_vs_random.py"
import numpy as np
from tvla import SBOX, KEY, welch_t, acquire, unprotected

rng = np.random.default_rng(2026)                    # fixed seed
N, FIXED, C = 5000, 0x00, 4.5                        # traces per data set, fixed plaintext byte, threshold
sets = [acquire(N, FIXED, rng, unprotected) for _ in range(2)]
ts = []
for d, (fx, pts, T) in enumerate(sets, 1):
    t = welch_t(T[fx], T[~fx])
    ts.append(t)
    print(f"set {d}: {fx.sum()} fixed, {(~fx).sum()} random traces; "
          f"|t| > {C} at samples {np.flatnonzero(abs(t) > C).tolist()}")
    print("  t at samples 5, 12, 19: " + ", ".join(f"{t[j]:+.1f}" for j in (5, 12, 19)))
t1, t2 = ts
fail = np.flatnonzero(((t1 > C) & (t2 > C)) | ((t1 < -C) & (t2 < -C)))
print(f"fixed vs random fails at samples {fail.tolist()}")
for d, (fx, pts, T) in enumerate(sets, 1):           # specific test on the random traces
    R, bit = T[~fx], (SBOX[pts[~fx] ^ KEY] & 1).astype(bool)
    t = welch_t(R[bit], R[~bit])
    print(f"set {d}, split by bit 0 of S(p ^ k): t at 5, 12, 19 = "
          + ", ".join(f"{t[j]:+.1f}" for j in (5, 12, 19)) + f"; largest |t| elsewhere {np.delete(abs(t), [5, 12, 19]).max():.1f}")
```

```text output-of="fixed_vs_random"
set 1: 2498 fixed, 2502 random traces; |t| > 4.5 at samples [5, 19]
  t at samples 5, 12, 19: -35.1, +1.3, +7.9
set 2: 2529 fixed, 2471 random traces; |t| > 4.5 at samples [5, 19]
  t at samples 5, 12, 19: -35.2, +0.3, +7.6
fixed vs random fails at samples [5, 19]
set 1, split by bit 0 of S(p ^ k): t at 5, 12, 19 = -2.9, -1.4, +4.3; largest |t| elsewhere 1.6
set 2, split by bit 0 of S(p ^ k): t at 5, 12, 19 = -1.3, -0.0, +6.1; largest |t| elsewhere 2.4
```

Each sample can be predicted from the previous section. With about 2500 traces per class, a mean difference $\Delta$ gives an expected $t$ of $\Delta / \sqrt{(16 + 18)/2500} = 8.57\,\Delta$.

- **Sample 5** handles $p$ itself. The fixed byte `0x00` has weight 0, so $\Delta = -4$ and the expected $t$ is $-34.3$. Both sets give about $-35$.
- **Sample 12** handles $p \oplus k = \mathtt{0x2b}$, whose weight is 4, exactly the random average. The means agree, the expected $t$ is 0, and the measured values are 1.3 and 0.3. The sample leaks, and the test is blind to it with this fixed input.
- **Sample 19** handles $S(\mathtt{0x2b}) = \mathtt{0xf1}$, of weight 5, so $\Delta = 1$ and the expected $t$ is 8.6. Both sets cross 4.5, at 7.9 and 7.6.

The device fails at samples 5 and 19 (Figure 2, top). The failure at sample 5 says only that the device loads a plaintext it was given, which is no secret. This is why Goodwill and his co-authors counted only the middle third of the AES computation in the fixed-versus-random verdict.

![Two panels of t against sample index 0 to 29 for data set 1 (blue) and data set 2 (grey), with dashed red lines at plus and minus 4.5. Top, fixed against random plaintext: both sets dip to about minus 35 at sample 5 and rise to about 8 at sample 19; sample 12 stays near 0. Bottom, random traces split by bit 0 of the S-box output: sample 19 rises to about 4 in set 1 and 6 in set 2, sample 5 dips to about minus 3 and minus 1, and the other samples stay within 2.5 of 0.](figures/ttrace.svg)

*Figure 2. The t-traces of both data sets. Top: fixed versus random. Bottom: the specific test on one S-box output bit.*

The specific test answers a different question: does the power depend on bit 0 of the S-box output? It peaks at sample 19, where the bit itself is handled (Figure 2, bottom). Each of its classes holds about 1250 traces, and the bit changes the weight by 1 against a variance of $16 + 7/4 = 17.75$ from the noise and the other seven bits, so the expected $t$ is

$$
\frac{1}{\sqrt{2 \times 17.75/1250}} = 5.93 .
$$

Set 2 crossed 4.5 and set 1, at 4.3, did not, so by the two-set rule this specific test does not fail. With an expected $t$ of 5.93 and a standard deviation of 1, each set crosses with probability 0.92 and both cross with probability only 0.85. A real leak near the threshold is missed in about one experiment in seven, which is the price of demanding agreement between two data sets.

Sample 5 is not silent. For a fixed key the S-box output is a function of the plaintext, so the split also divides the plaintexts unevenly: their mean Hamming weight differs by 0.39 between the classes, which gives an expected $t$ of about $-2.3$ here, and the runs show $-2.9$ and $-1.3$. With four times the traces it would cross the threshold. This is why Goodwill and his co-authors run the specific tests on a middle round, where diffusion has made each intermediate bit almost independent of any single input byte.

<Quiz id="q3" />

## Many samples, many chances {#multiple}

The threshold 4.5 was chosen for one test. When nothing leaks and the traces are large, $t$ at one sample follows the standard normal distribution, and [its absolute value exceeds 4.5 with probability](/testing-for-timing-leaks-welch-and-dudect#threshold)

$$
2\,Q(4.5) = 6.8 \times 10^{-6} ,
$$

where $Q(z)$ is the probability that a standard normal variable exceeds $z$. A t-trace with $m$ samples performs $m$ tests. If they were independent, the probability of at least one false alarm somewhere would be

$$
1 - \left(1 - 6.8 \times 10^{-6}\right)^m .
$$

For a trace of 100000 samples, a modest length for an oscilloscope, that is 0.49: a coin toss decides whether a perfectly secure device fails. Neighbouring samples are correlated, so the real rate is somewhat lower, but the problem remains.

The two-set rule is TVLA's answer. A chance crossing in one data set is unlikely to repeat at the same sample with the same sign in an independent set, so the per-sample false-alarm probability drops to $2\,Q(4.5)^2 = 2.3 \times 10^{-11}$, while a real leak shows up in both sets. A second answer, standard in statistics, is a stricter threshold. The Bonferroni correction gives each of the $m$ samples the level $\alpha/m$, which keeps the chance of any false alarm in the whole trace below $\alpha$. The program computes both, and then checks the rule with 1000 experiments on traces that do not leak.

<details><summary>Full program</summary>

```python title="false_alarms.py"
import numpy as np
from math import erfc, log1p, expm1, sqrt

Q = lambda z: 0.5 * erfc(z / sqrt(2))               # P(Z > z) for a standard normal Z
def Qinv(p, lo=0.0, hi=40.0):                        # the z with Q(z) = p, by bisection
    for _ in range(200):
        lo, hi = ((lo + hi) / 2, hi) if Q((lo + hi) / 2) > p else (lo, (lo + hi) / 2)
    return lo

p1, p2 = 2 * Q(4.5), 2 * Q(4.5) ** 2                 # one test; two sets, same point and sign
print(f"one sample: P(|t| > 4.5) = {p1:.2e}; both sets, same sign: {p2:.2e}")
for m in (1000, 10_000, 100_000, 1_000_000):
    one, two = -expm1(m * log1p(-p1)), -expm1(m * log1p(-p2))
    print(f"m = {m:>9,}: any false alarm {one:.4f}, with two sets {two:.1e}, "
          f"threshold for 1e-5 per trace {Qinv(1e-5 / (2 * m)):.2f}")

rng = np.random.default_rng(2026)                    # fixed seed
EXP, M, n = 1000, 5000, 1000                         # experiments, samples per trace, traces per class
def t_values():      # Gaussian traces, no leak: class means and variances drawn from their exact laws
    mf, mr = rng.normal(0, 1 / sqrt(n), (2, EXP, M))
    vf, vr = rng.chisquare(n - 1, (2, EXP, M)) / (n - 1)
    return (mf - mr) / np.sqrt((vf + vr) / n)
t1, t2 = t_values(), t_values()
any1 = (abs(t1) > 4.5).any(axis=1)
both = (((t1 > 4.5) & (t2 > 4.5)) | ((t1 < -4.5) & (t2 < -4.5))).any(axis=1)
print(f"{EXP} experiments, {M} samples, no leak: one set fails {any1.sum()}, two-set rule fails {both.sum()}")
```

</details>

```text output-of="false_alarms"
one sample: P(|t| > 4.5) = 6.80e-06; both sets, same sign: 2.31e-11
m =     1,000: any false alarm 0.0068, with two sets 2.3e-08, threshold for 1e-5 per trace 5.73
m =    10,000: any false alarm 0.0657, with two sets 2.3e-07, threshold for 1e-5 per trace 6.11
m =   100,000: any false alarm 0.4931, with two sets 2.3e-06, threshold for 1e-5 per trace 6.47
m = 1,000,000: any false alarm 0.9989, with two sets 2.3e-05, threshold for 1e-5 per trace 6.81
1000 experiments, 5000 samples, no leak: one set fails 41, two-set rule fails 0
```

The experiments use 1000 traces per class and 5000 samples per trace, with Gaussian noise and no leak. Instead of generating every trace, the program draws each class's mean and variance at each sample from their exact distributions, which gives the same $t$ values far faster. A single data set failed 41 of the 1000 secure devices, close to the 3.3% the formula predicts for 5000 samples. The two-set rule failed none. Figure 3 shows how the two curves grow with the trace length: with one data set, a secure device is all but certain to fail once a trace exceeds a million samples, while the two-set rule reaches only $2.3 \times 10^{-4}$ at ten million.

![Log-log plot of the probability of at least one false alarm against the number of samples per trace, from 100 to 10 million. The blue curve, one data set at threshold 4.5, rises from about 0.0007 to almost 1. The grey curve, the two-set rule, stays below 0.001 everywhere.](figures/false-alarms.svg)

*Figure 3. The chance that a device that does not leak fails somewhere in its trace, for one data set and for the two-set rule.*

The Bonferroni thresholds in the output, from 5.73 for 1000 samples to 6.81 for a million, keep the chance of any false alarm in the trace below $10^{-5}$ with a single data set. Both remedies cost detection power. A higher threshold needs more traces to reach, and requiring two data sets splits the traces in half, so each set's $t$ is smaller by a factor of $\sqrt 2$ than one test on all of them would give. Looking at the t-trace repeatedly while traces accumulate, and stopping at the first crossing, adds [more chances for a false alarm](/testing-for-timing-leaks-welch-and-dudect#threshold); TVLA allows an early stop only for a failure that both sets confirm.

<Quiz id="q4" />

## Masked implementations and higher orders {#higher-order}

[Masking](/masking-in-software#shares) splits every sensitive value $v$ into shares, for example $v \oplus m$ and $m$ with a fresh random mask $m$ in every encryption. Each share on its own is a uniformly random byte whatever $v$ is, so a first-order test on a well-masked design finds nothing. The leak has moved into how the samples vary together, and finding it takes a higher-order test.

**Shares in one cycle.** In hardware both shares often switch in the same clock cycle, a case the [hardware masking chapter](/masking-in-hardware#glitches) takes up, and one sample sees the sum $\mathrm{HW}(v \oplus m) + \mathrm{HW}(m)$. Look at one bit position. If the bit of $v$ is 0, both share bits equal the mask bit, so they contribute 0 or 2 with equal probability, a mean of 1 and a variance of 1. If the bit of $v$ is 1, the share bits are complementary and always contribute exactly 1, with variance 0. Adding the eight bits, the sample has mean 8 for every $v$ and variance $8 - \mathrm{HW}(v) + \sigma^2$. The mean carries no information, but the variance does.

With the fixed input chosen so that $v = S(p \oplus k) = \mathtt{0x00}$, the fixed class has variance $8 + \sigma^2$. For a random $v$ the average of $8 - \mathrm{HW}(v)$ is 4, so the random class has variance $4 + \sigma^2$. A **second-order univariate test**, the [centred-square test of the timing chapter](/testing-for-timing-leaks-welch-and-dudect#higher-order) applied at every sample, turns that difference in variance into a difference in means. It replaces every sample by its squared distance from its class's own mean,

$$
y = \left(x - \bar x_{\text{class}}\right)^2 ,
$$

and runs Welch's test on the $y$ values. The mean of $y$ is the class variance, so with $\sigma = 4$ the two classes have $y$ means of 24 and 20 (Figure 4).

![Top: two bell curves centred on 8, a wider blue one for the fixed class with variance 9 and a narrower red one for the random class with variance 5, drawn with noise of standard deviation 1. Middle: each value is centred with its class mean and squared. Bottom: two bars for the mean of the squared values, 9 for fixed and 5 for random.](figures/preprocess.svg)

*Figure 4. Second-order preprocessing, drawn with $\sigma = 1$ so the widths are easy to see: equal means, different variances, then different means of the centred squares.*

**Shares at different times.** Software processes the shares in different instructions, so the mask appears at one sample and the masked value at another. Each sample is a uniform random byte in both classes, at every order, and no univariate test can see anything. The **bivariate** test combines the two samples with a centred product, $y = (x_a - \bar x_a)(x_b - \bar x_b)$, the combination that [second-order CPA](/correlation-power-analysis#defences) uses. For one bit, $(m_i - \tfrac12)$ times $(v_i \oplus m_i - \tfrac12)$ averages $+\tfrac14$ when $v_i = 0$ and $-\tfrac14$ when $v_i = 1$, so the product averages $2 - \mathrm{HW}(v)/2$: that is 2 for the fixed class with $v = \mathtt{0x00}$ and 0 for the random class. The noise is independent of both, so the averages do not change. The program runs all three tests on both kinds of design, with 20000 interleaved traces each.

```python title="masked.py"
import numpy as np
from tvla import welch_t, acquire, masked

rng = np.random.default_rng(2026)                    # fixed seed
N, FIXED = 20_000, 0x79                              # traces; S(0x79 ^ 0x2b) = 0x00
centred = lambda X: X - X.mean(axis=0)               # subtract the class's own mean
res = {}
for hw in (True, False):
    fx, pts, T = acquire(N, FIXED, rng, lambda p, r: masked(p, r, hardware=hw))
    F, R = T[fx], T[~fx]
    t1 = welch_t(F, R)                               # first order: raw samples
    t2 = welch_t(centred(F) ** 2, centred(R) ** 2)   # second order, one sample at a time
    pair = lambda X: (centred(X)[:, 12] * centred(X)[:, 19])[:, None]
    tb = welch_t(pair(F), pair(R))[0]                # second order, samples 12 and 19 combined
    res[hw] = (t1, t2, tb)
    print("hardware (shares in one cycle):" if hw else "software (shares at 12 and 19):")
    print(f"  first order    largest |t| {abs(t1).max():5.1f} at sample {abs(t1).argmax()}")
    print(f"  second order   largest |t| {abs(t2).max():5.1f} at sample {abs(t2).argmax()}")
    print(f"  pair 12 x 19   t = {tb:+.1f}")
```

```text output-of="masked"
hardware (shares in one cycle):
  first order    largest |t|   2.0 at sample 13
  second order   largest |t|  10.3 at sample 19
  pair 12 x 19   t = +1.2
software (shares at 12 and 19):
  first order    largest |t|   2.9 at sample 16
  second order   largest |t|   2.3 at sample 26
  pair 12 x 19   t = +7.9
```

Both designs pass the first-order test everywhere. The hardware design fails the univariate second-order test at sample 19 with $t = 10.3$ (Figure 5), and the software design passes it and fails only the bivariate test, with $t = 7.9$. Each test detects only the kind of dependence it was built for.

![Two panels of t against sample index for 20000 simulated traces of the masked design whose shares switch in one cycle, with dashed lines at plus and minus 4.5. Top, first order: t stays inside the lines everywhere. Bottom, second order: t reaches about 10 at sample 19 and stays inside elsewhere.](figures/masked.svg)

*Figure 5. The masked hardware design passes the first-order test and fails the second-order test at the sample where both shares switch.*

**Higher orders in general.** A design that splits each value into $d$ shares, every $d - 1$ of which are jointly independent of $v$, leaks first in the $d$-th moment. Schneider and Moradi worked out the tests in detail: at order $d$, each sample is centred and raised to the power $d$; from the third order on it is also standardised, divided by the class's standard deviation raised to the power $d$, so that a difference in variance does not masquerade as a third-order effect. Multivariate tests multiply centred samples from $d$ different times. In a trace of 1000 samples there are $1000 \times 999/2 = 499500$ pairs, and every pair is one more chance for a false alarm, so analysts restrict pairs to windows where the shares are expected.

> [!DEEPER] Going deeper
> Higher-order tests on millions of traces need the central moments of every sample, up to order $2d$, because the variance of the preprocessed values enters the denominator of $t$. Computing them by first passing over the traces for the means and then again for the moments needs every trace twice. Schneider and Moradi gave one-pass update formulas in the style of Welford's method for the variance: when a trace with value $x$ joins a class of $n$ traces with mean $\mu$, the mean moves by $\delta/(n+1)$ with $\delta = x - \mu$, and each central sum $M_p = \sum (x_i - \mu)^p$ is updated from the lower sums $M_2, \ldots, M_{p-1}$ and $\delta$ alone. These updates are numerically stable, unlike the textbook formulas that subtract large raw moments, and they let a laboratory compute every order while the traces are still being collected.

## How many traces a higher-order test needs {#trace-counts}

Masking leaves the second-order dependence in place, but it makes the test that finds it expensive. For 95% detection, a test's expected $t$ must reach $4.5 + 1.645 = 6.145$, as in the [timing-test chapter](/testing-for-timing-leaks-welch-and-dudect#samples), which with $n$ traces per class needs

$$
n = \frac{6.145^2\,(\mathrm{Var}_F + \mathrm{Var}_R)}{\Delta^2},
$$

where $\Delta$ and the variances belong to whatever values enter the test: raw samples at first order, the centred squares at second order. For the squares, $\mathrm{Var}(y) = \mu_4 - \mathrm{Var}(x)^2$ with $\mu_4$ the fourth central moment of $x$, which the program computes exactly for the leakage plus Gaussian noise. It compares the unprotected sample $\mathrm{HW}(v)$ with the masked hardware sample, both with the fixed S-box output `0x00`.

<details><summary>Full program</summary>

```python title="orders.py"
from math import comb

Z = 4.5 + 1.645                                      # expected t that crosses 4.5 in 95% of tests
def moments(pmf):                                    # mean, variance, 4th central moment of {value: prob}
    mu = sum(x * p for x, p in pmf.items())
    return mu, *(sum((x - mu) ** k * p for x, p in pmf.items()) for k in (2, 4))
binom = lambda n, f=1: {f * k: comb(n, k) / 2 ** n for k in range(n + 1)}
# Fixed input: S-box output 0x00. Random input: S-box output uniform.
# Unprotected sample: HW(v).  Masked in hardware: HW(v ^ m) + HW(m).
first = {"F": binom(8, 0), "R": binom(8)}           # HW(0) = 0 always; HW of a random byte
second = {"F": binom(8, 2), "R": binom(16)}         # 2 HW(m); two independent random bytes
print("sigma   1st order   2nd order   ratio   (traces per class for 95% detection)")
for s in (1, 2, 4, 8, 16):
    (mF, vF, _), (mR, vR, _) = moments(first["F"]), moments(first["R"])
    n1 = Z ** 2 * (vF + vR + 2 * s * s) / (mF - mR) ** 2
    y = {}
    for c, pmf in second.items():                    # y = (x - mean)^2 with x = L + Gaussian noise
        _, v, m4 = moments(pmf)
        y[c] = (v + s * s, m4 + 6 * v * s * s + 3 * s ** 4 - (v + s * s) ** 2)   # mean, variance of y
    n2 = Z ** 2 * (y["F"][1] + y["R"][1]) / (y["F"][0] - y["R"][0]) ** 2
    print(f"{s:5d} {n1:11,.0f} {n2:11,.0f} {n2 / n1:7.0f}")
```

</details>

```text output-of="orders"
sigma   1st order   2nd order   ratio   (traces per class for 95% detection)
    1           9         458      48
    2          24         939      40
    4          80       4,564      57
    8         307      46,253     151
   16       1,213     648,012     534
```

At the chapter's noise level, $\sigma = 4$, the unprotected sample is detected with 80 traces per class and the masked one needs 4,564. The masked simulation above used about 10000 per class, which is why its $t = 10.3$ cleared the threshold comfortably. The ratio grows with the noise. Doubling $\sigma$ from 8 to 16 multiplies the first-order count by about 4, since its variance grows as $\sigma^2$, and the second-order count by about 14, approaching 16, since the variance of a square grows as $\sigma^4$. This is the reason masking works in practice: each extra share raises the power of $\sigma$, and so the evaluator's trace budget must grow by the same power. A first-order pass therefore tells nothing about second-order leakage, and a second-order pass is weak evidence unless the trace count was large enough for that order.

<Quiz id="q5" />

## What a fail and a pass mean {#meaning}

**A fail detects a dependence and does not measure exploitability.** In the simulation, sample 5 fails at $t \approx -35$ because the plaintext is loaded, and no key can be recovered from that sample. A failure says that, with these traces, the power at some sample depends on the input. It does not say which intermediate is responsible, whether it involves the key, or how many traces an attack would need. Specific tests narrow down the intermediate, and an attack with a key-rank estimate measures the cost. Goodwill and his co-authors chose to fail devices without key extraction on purpose: for certification it is cheaper and more repeatable to fail on any significant dependence than to argue about whether some cleverer attack could exploit it.

**A pass is a statement about one experiment.** It holds for this number of traces, these input classes, these orders and sample combinations, this measurement setup and this noise. Several limits follow.

- **Finite traces.** A pass at $N$ traces rules out only leaks large enough to show at $N$. A failure at $10N$ is entirely consistent with it, and a determined attacker may collect $10N$.
- **The fixed input.** Sample 12 in the simulation leaks, and the test was blind to it because the fixed byte had the average weight. A pass with one fixed input does not cover other inputs, which is why the fixed input is chosen to make intermediates extreme, and why several fixed inputs are better than one.
- **The orders tested.** The masked designs passed the first-order test, and the software design passed the second-order univariate test as well.
- **The setup.** A probe with [too little bandwidth](/power-measurement-setups#sampling), [heavy filtering](/power-measurement-setups#filtering) or [poor trace alignment](/power-measurement-setups#misalignment) removes leakage before the statistics see it.

Standaert (CARDIS 2018) made the general point that the t-test answers a detection question. Its $|t|$ grows with the number of traces, so a larger $|t|$ on one device than on another says nothing about which is easier to attack. Mather, Oswald, Bandenburg and Wójcik (ASIACRYPT 2013) showed how to compute, before measuring, the number of traces a detection test needs to find an effect of a given size with a stated power. A useful pass report therefore states $N$, the orders and sample pairs tested, and the smallest effect that $N$ would have detected with high probability, as the [timing-test chapter computes](/testing-for-timing-leaks-welch-and-dudect#samples).

<Quiz id="q6" />

## Pitfalls in practice {#pitfalls}

The common ways a TVLA result goes wrong fall into a few groups.

1. **Class order.** Collecting all fixed traces and then all random ones lets temperature or supply drift masquerade as leakage across the whole trace. Interleave the classes with a random choice per trace.
2. **Class-dependent alignment.** If the fixed input makes some operation take a different number of cycles, everything after it is [shifted](/power-measurement-setups#misalignment) in one class. The test fails correctly, since timing depends on data, but at samples far from the cause. Locate the first failing sample before blaming later ones.
3. **Input and output processing.** Loading the plaintext and returning the ciphertext always depend on the input. Restrict the verdict to the region of interest, or use specific tests on intermediates of a middle round, which are almost independent of the input bytes.
4. **Masks switched off, or a weak generator.** If the device lets the evaluator disable its masks, a quick run with masks off should fail at first order. That proves the setup can see leakage at all, so a later pass with masks on means something. A masking generator with short-period or biased output brings first-order leakage back.
5. **The wrong preprocessing.** Centre with each class's own mean, use standardised moments from the third order on, and test pairs of samples when shares are processed at different times.
6. **Too many comparisons.** Every sample, every pair, every specific test and every look at a growing data set is another chance for a false alarm. Confirm on an independent data set or raise the threshold.
7. **A single number as a verdict.** $|t|$ grows with $N$ and cannot rank devices or predict an attack's cost.

> [!DEEPER] Going deeper
> Fixed versus random is not the only design of classes. Durvaux and Standaert (EUROCRYPT 2016) showed that comparing two different fixed inputs, fixed versus fixed, often needs fewer traces, because neither class carries the variance of random data, so the denominator of $t$ holds noise alone. The price is that a leak shows only where the two fixed inputs give different intermediates. They also proposed a correlation-based test that, from a profiling set, locates the samples where a leak lives, which is the first step of a [template attack](/template-and-profiled-attacks). With fewer than about 100 traces per class, $t$ follows a Student distribution with Welch's degrees of freedom rather than the normal one, and Goodwill and his co-authors required the corrected critical value there instead of 4.5.

<Quiz id="q7" />

## TVLA in standards and certification {#standards}

ISO/IEC 17825, first published in 2016 and revised in 2024, specifies the non-invasive attack mitigation test metrics for security levels 3 and 4 of ISO/IEC 19790, the international standard for cryptographic modules on which FIPS 140-3 is built. Its leakage tests for differential power and electromagnetic analysis are TVLA-style Welch tests. Whitnall and Oswald (ASIACRYPT 2019) analysed the 2016 edition statistically and found serious problems in how it adapted the original guidelines, among them how it controls false positives across many tests and ambiguities in its acquisition rules. A reader of any certification report should therefore ask how many traces were used, which classes and orders were tested, how false alarms were controlled, and how small a leak the test could have seen.

Figure 6 puts the decisions in order. A first-order failure is followed by locating the leak and either fixing it or measuring its cost with attacks. A first-order pass on a masked design is followed by higher-order tests with enough traces for the order. A final pass is reported with its number of traces and the orders tested.

![A flow chart. Collect two interleaved fixed-versus-random data sets and compute Welch's t at every sample, first order to begin with. If |t| exceeds 4.5 at the same sample with the same sign in both sets, a leak is detected: locate it with specific tests, then fix it or attack it. If not, and the design is masked with an order not yet tested, preprocess for that order and compute t again. Otherwise the device passes at N traces and order d, with N, the orders tested and the smallest detectable effect reported.](figures/decision.svg)

*Figure 6. From a t-trace to a conclusion.*

The next chapter, [template attacks](/template-and-profiled-attacks), starts from the other end: an attacker who owns an identical device, profiles its leakage in detail, and needs only a handful of traces from the target.

## A last exercise {#exercise}

A masked AES coprocessor stores both shares of every S-box output in one register, so they switch in the same cycle. An evaluator collects two interleaved data sets of 50000 traces each, fixed versus random, with 20000 samples per trace.

1. The first-order t-traces never exceed 3.9 in absolute value. What may the evaluator conclude?
2. In the second-order univariate test, set 1 shows $t = +5.6$ at sample 8,412 and set 2 shows $t = +6.3$ at the same sample. Does the device fail, and what does that tell the vendor about the key?
3. With one data set and threshold 4.5, how likely is at least one false alarm somewhere in a 20000-sample t-trace of a device that does not leak?

> [!SOLUTION] Show solution
> 1. Only that no first-order leak was detected with about 25000 traces per class in each set, for this fixed input. Because the design is masked, the first-order result is expected; the relevant test is the second-order one, where the shares combine.
> 2. Yes. Both sets exceed $+4.5$ at the same sample with the same sign, so under the two-set rule the device fails the second-order test. The failure shows that the variance of the power at that sample depends on the data, as it does when two shares switch together. It does not say how many traces a second-order attack needs to recover the key; for that the vendor would run a second-order attack and estimate the key rank, or fix the leak, for example by separating the shares in time or adding shares.
> 3. With $m = 20000$ independent samples,
>
>    $$
>    1 - \left(1 - 6.8 \times 10^{-6}\right)^{20000} = 0.127 ,
>    $$
>
>    about one chance in eight. This is why the procedure demands agreement between two data sets.

## Sources {#sources}

- Goodwill, Jun, Jaffe and Rohatgi, "A testing methodology for side-channel resistance validation", NIST Non-Invasive Attack Testing Workshop, 2011.
- Schneider and Moradi, "Leakage assessment methodology: a clear roadmap for side-channel evaluations", CHES 2015; extended version in the Journal of Cryptographic Engineering, 2016.
- ISO/IEC 17825:2024, "Testing methods for the mitigation of non-invasive attack classes against cryptographic modules".
- Whitnall and Oswald, "A critical analysis of ISO 17825", ASIACRYPT 2019.
- Standaert, "How (not) to use Welch's t-test in side-channel security evaluations", CARDIS 2018.
- Mather, Oswald, Bandenburg and Wójcik, "Does my device leak information? An a priori statistical power analysis of leakage detection tests", ASIACRYPT 2013.
- Durvaux and Standaert, "From improved leakage detection to the detection of points of interests in leakage traces", EUROCRYPT 2016.
- Mangard, Oswald and Popp, *Power Analysis Attacks: Revealing the Secrets of Smart Cards*, Springer, 2007.
