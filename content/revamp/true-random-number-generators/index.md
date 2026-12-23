---
title: "True Random Number Generators: Entropy Sources, Health Tests, Conditioning and the RISC-V Seed CSR"
slug: "true-random-number-generators"
date: "2026-12-24"
updated: "2026-12-24"
description: "How a chip turns physical noise into random bits it can trust: min-entropy, ring-oscillator jitter, the SP 800-90B health tests and their cutoffs, conditioning, deterministic generators, a frequency-injection attack, and the RISC-V seed CSR."
tags: [hardware-security, trng, entropy, min-entropy, health-tests, drbg, sp-800-90, zkr, risc-v]
series: "hardware-security"
series_order: 148
teaches: [hws-entropy-source, hws-ro-jitter-trng, hws-health-tests, hws-conditioning-and-drbg, hws-zkr-seed-csr]
mentions: [entropy, hws-key-lifecycle]
prerequisites: [physically-unclonable-functions]
merged_from: []
---

Every key a chip generates, every nonce its memory engine draws and every mask that protects an AES round against power analysis starts as a handful of random bits. If an attacker can predict those bits, the cipher protects nothing: a 128-bit key made from 40 bits of real randomness has only [40 bits of strength](/crypto-essentials-for-hardware-security#strength). A program cannot create randomness, because a program started twice from the same state does the same thing twice, so the randomness has to come from a physical process in hardware.

A true random number generator (TRNG) turns physical noise into bits. This chapter follows the chain that NIST's SP 800-90 documents standardise and that RISC-V exposes through its `seed` CSR: a noise source, the health tests that watch it, a conditioner that concentrates its entropy, and a deterministic generator that stretches the result. Every source in the chapter is a simulated model, stated where it is used.

**Prerequisites:** [Physically unclonable functions](/physically-unclonable-functions) for how noise and manufacturing variation behave in silicon, [entropy](/probability-and-statistics-for-ml#entropy) for Shannon's definition, and [HMAC](/hashes-macs-and-lightweight-aead#hmac) for the keyed hash the conditioner and the generator use.

## From noise to random bits {#rbg-chain}

NIST divides a random bit generator (RBG) into two halves, shown in Figure 1.

The **entropy source** is the physical half. Its **noise source** is an analog process that nobody can predict exactly: thermal noise in a transistor, the timing jitter of a free-running oscillator, or the value a metastable latch settles to. A **digitizer** samples the noise into bits or small symbols. **Health tests** watch the raw samples for failures, and an optional **conditioner** compresses the samples so that each output bit carries more entropy. NIST SP 800-90B (2018) says how to build an entropy source and how to assess it.

The **deterministic random bit generator** (DRBG) is the algorithmic half. It is a cryptographic algorithm with a secret internal state, seeded from the entropy source, that produces any number of bits an attacker cannot tell apart from random as long as the seed is unknown. SP 800-90A (revision 1, 2015) specifies the DRBGs, and SP 800-90C (2025) says how to assemble an entropy source and a DRBG into a complete RBG.

![A pipeline. Inside a dashed box labelled entropy source and SP 800-90B: a noise source box, a digitizer, a health-test block that can raise an alarm that stops output, and a conditioner. An arrow labelled seed leads from the conditioner down to a DRBG box with secret state K and V, labelled SP 800-90A, which outputs random bits for keys, nonces and masks. A line at the bottom says that SP 800-90C covers assembling the whole chain.](figures/rbg-pipeline.svg)

*Figure 1. The random bit generator chain and the standard that covers each part.*

The two halves have opposite strengths. A noise source is unpredictable but slow, biased and fragile: the ring oscillator modelled below delivers tens of thousands of good bits per second and fails silently if its noise disappears. A DRBG is fast and uniform but holds exactly as much unpredictability as its seed.

A **TRNG** usually means the entropy source. A **pseudo-random number generator** (PRNG) is any deterministic generator; a cryptographically secure one is a DRBG. The generators seeded with 2026 in this chapter's programs are non-cryptographic PRNGs, fine for reproducible experiments and useless for keys.

## Min-entropy: the measure an attacker cares about {#min-entropy}

Shannon entropy, $H = -\sum_i p_i \log_2 p_i$, is the average number of bits needed to describe an outcome. An attacker guessing a key cares instead about how often their single best guess is right, and min-entropy measures exactly that.

> [!DEFINITION] Min-entropy
> A random variable $X$ whose most likely value has probability $p_{\max}$ has min-entropy $H_\infty(X) = -\log_2 p_{\max}$. An attacker's best first guess succeeds with probability $p_{\max} = 2^{-H_\infty}$.

A [biased bit](/physically-unclonable-functions#bias) shows the difference. Let the bit be 1 with probability $p = 0.6$:

$$
\begin{aligned}
H &= -0.6 \log_2 0.6 - 0.4 \log_2 0.4 = 0.971,\\
H_\infty &= -\log_2 0.6 = 0.737 .
\end{aligned}
$$

Shannon entropy rates the bit as almost perfect. Min-entropy records that an attacker who always guesses 1 is right 60% of the time.

Min-entropy is never larger than Shannon entropy, and the gap can be large. Take an 8-bit sample that is 0 half the time and otherwise uniform over the other 255 values. Its Shannon entropy is $1 + 0.5 \log_2 255 = 4.997$ bits, but its min-entropy is $-\log_2 0.5 = 1$ bit, because the guess "0" is right half the time. A key assembled from 16 such samples has about 80 bits of Shannon entropy and 16 bits of min-entropy, and an attacker who tries the all-zero key first succeeds with probability $2^{-16}$.

SP 800-90B and the RISC-V specification therefore rate entropy sources in min-entropy per sample. Figure 2 compares the two measures for one biased bit.

![Two curves over the probability p of a 1, from 0 to 1. Shannon entropy is a smooth hump reaching 1 bit at p = 0.5. Min-entropy is a tent below it that also reaches 1 bit at p = 0.5. At p = 0.6 Shannon entropy is 0.971 bits and min-entropy is 0.737 bits.](figures/entropy-measures.svg)

*Figure 2. Shannon entropy and min-entropy of one bit that is 1 with probability p.*

The entropy per bit is called the entropy rate. A source with a min-entropy rate of 0.5 needs 256 raw bits to deliver 128 bits of min-entropy, and the [conditioner](#conditioning) then compresses those 256 bits into fewer, denser ones.

<Quiz id="q1" />

<Quiz id="q2" />

## A ring oscillator as a noise source {#ring-oscillator}

The most common noise source in digital chips needs no analog design. A **ring oscillator**, as in the [RO PUF](/physically-unclonable-functions#ro-puf), is an odd number $N$ of inverters connected in a loop. The loop has no stable state, so a transition runs around it forever and the output toggles with period $T_0 = 2 N t_d$, where $t_d$ is the delay of one inverter. With $N = 5$ and $t_d = 100$ ps, $T_0 = 1$ ns, a 1 GHz oscillator.

Each inverter's delay changes slightly from one transition to the next, because thermal noise in its transistors moves the moment its output crosses the switching threshold. This **jitter** is small. The model in this chapter uses 2 ps of standard deviation per period, 0.2% of $T_0$. It becomes useful because it accumulates: the phase of a free-running oscillator performs a random walk, and after $n$ periods, independent jitters of standard deviation $\sigma$ add up to a standard deviation of $\sigma\sqrt{n}$.

A TRNG reads that phase with a second, slower and independent clock. A D flip-flop samples the ring's output once every $n$ ring periods, as Figure 3 shows. If the accumulated jitter is large compared with the period, the sampling edge lands at an unpredictable point of the ring's cycle and the bit is unpredictable. With 2 ps per period, sampling every 10,000 periods gives $2\sqrt{10\,000} = 200$ ps of accumulated jitter, a fifth of a period, and sampling every 62,500 periods gives 500 ps, half a period.

![Top: five inverters in a loop, with the ring's output going to the D input of a flip-flop whose clock input is a slow sampling clock. Bottom: the ring's square wave over time. The early edges are sharp, and later edges are drawn as shaded bands that grow wider, showing jitter that accumulates. A dashed sampling instant falls inside a late band about as wide as half a period, so the sampled bit could be 0 or 1.](figures/ring-oscillator.svg)

*Figure 3. A ring oscillator sampled by a slow clock. The edges' uncertainty grows with time, and a sample is unpredictable once that uncertainty covers about half a period.*

**How much entropy one sample carries.** Measure the phase in periods, so that the ring's output is 1 for phases in $[0, 0.5)$ and 0 for phases in $[0.5, 1)$, and write $s = (\sigma/T_0)\sqrt{n}$ for the accumulated jitter in periods. The worst case for the designer is an attacker who knows the phase at the previous sample exactly. The only uncertainty left is the new jitter $g$, a Gaussian with standard deviation $s$ around a phase the attacker can compute. The attacker's guess is right most often when that predicted phase lies in the middle of a half period, at 0.25, and then

$$
p_{\max} = \sum_{k} \Pr\big[\,|g - k| < 0.25\,\big],
$$

where $g \sim \mathcal{N}(0, s^2)$ and the sum runs over all integers $k$ because the phase wraps around. The bound on the min-entropy per sample is $-\log_2 p_{\max}$, and the last column is the bit rate of a 1 GHz ring:

| $n$ | $s$ | $H_\infty$ bound | bits/s |
|---|---|---|---|
| 2,500 | 0.1 | 0.018 | 400,000 |
| 10,000 | 0.2 | 0.342 | 100,000 |
| 22,500 | 0.3 | 0.718 | 44,444 |
| 62,500 | 0.5 | 0.987 | 16,000 |

This is the central trade-off of every jitter-based TRNG: entropy per bit grows only by waiting. Designs gain speed by XORing the bits of several independent rings, or by accepting 0.3-bit samples and conditioning them harder.

A model of this kind is what SP 800-90B and the German AIS 31 scheme ask a designer for: a physical argument for a lower bound on the entropy. Baudet, Lubicz, Micolod and Tassiaux analysed oscillator-based generators this way (Journal of Cryptology, 2011). The assumptions show where real designs fail. The jitter must be independent from period to period, which flicker noise is not. The sampling clock must be independent of the ring. Only jitter that nobody controls may be counted, and jitter injected through the supply is controlled by whoever injects it, which [frequency injection](#frequency-injection) exploits.

**Simulating the source.** The program samples the model one million times for each of four sampling intervals. Each sample advances the phase by a fixed 0.3 period (the fractional part of the interval) plus Gaussian jitter of standard deviation $s$. The **frequency estimate** counts how often the more common bit occurs. The **predictor estimate** learns, on the first half of the bits, which bit most often follows each pattern of 8 previous bits, and scores that rule on the second half. Both turn a success rate into min-entropy with a 99% upper confidence bound and $-\log_2$, as the [next section](#estimating) explains.

```python title="ro_model.py"
# Ring-oscillator TRNG model: a 1 ns ring sampled every n + 0.3 ring periods.
import numpy as np

rng = np.random.default_rng(2026)          # fixed seed: the same bits every run
JIT, DRIFT, N = 0.002, 0.3, 1_000_000      # jitter per period, drift per sample (periods)

def sample(n):                              # the bit is 1 while the ring output is high
    s = JIT * np.sqrt(n)                    # accumulated jitter, in periods
    phase = np.cumsum(DRIFT + rng.normal(0, s, N)) % 1.0
    return (phase < 0.5).astype(np.int64), s

def guess_rate(b, k=8):                     # predict each bit from the k bits before it
    ctx = sum(b[k - j:len(b) - j] << (j - 1) for j in range(1, k + 1))
    nxt, half = b[k:], (len(b) - k) // 2
    table = np.zeros((1 << k, 2))
    np.add.at(table, (ctx[:half], nxt[:half]), 1)       # learn on the first half
    return np.mean(table.argmax(axis=1)[ctx[half:]] == nxt[half:])   # score the second

def h(p, L):                                # SP 800-90B: 99% upper bound on p, then -log2
    return -np.log2(min(1, p + 2.576 * np.sqrt(p * (1 - p) / (L - 1))))

for n in (2_500, 10_000, 22_500, 62_500):
    b, s = sample(n)
    p = max(b.mean(), 1 - b.mean())
    print(f"n = {n:6d}  s = {s:.2f}  frequency H = {h(p, N):.3f}  "
          f"predictor H = {h(guess_rate(b), N // 2):.3f}")
```

```text output-of="ro_model.py"
n =   2500  s = 0.10  frequency H = 0.996  predictor H = 0.450
n =  10000  s = 0.20  frequency H = 0.995  predictor H = 0.800
n =  22500  s = 0.30  frequency H = 0.994  predictor H = 0.942
n =  62500  s = 0.50  frequency H = 0.993  predictor H = 0.996
```

Every frequency estimate is close to 1 bit, because the phase wanders across the whole period and ones and zeros occur equally often even when each bit is easy to predict from the ones before it. The predictor sees the order of the bits, and at $s = 0.1$ its estimate drops to 0.450 bits, still far above the model's bound of 0.018 bits: 8 previous bits reveal the phase only roughly. Figure 4 plots all three.

![Min-entropy per bit against the accumulated jitter s from 0 to 0.6 periods. A red curve, the model's lower bound, rises from near 0 at s = 0.05 to almost 1 bit at s = 0.5. Grey points, the frequency estimate, sit near 1 bit at every s. Blue points, the predictor estimate, lie between the curve and 1 bit: 0.45 at s = 0.1, 0.8 at s = 0.2, 0.94 at s = 0.3 and 0.996 at s = 0.5.](figures/jitter-entropy.svg)

*Figure 4. The model's lower bound and two statistical estimates for the simulated ring oscillator.*

This holds for every entropy source. A statistical test on the output can only show that the entropy is at most some value, and a cleverer test may lower it further; a lower bound has to come from a model of the physics. At $s = 0.5$ the bound and both estimates agree to within 0.01 bits, the regime a designer aims for.

> [!DEEPER] Going deeper
> The bound has a closed approximation. The probability that the ring is high at the sampling instant, for a predicted phase $\mu$, is a square wave smoothed by the Gaussian. Expanding the square wave in a Fourier series and using $\mathbb{E}[e^{2\pi i k g}] = e^{-2\pi^2 k^2 s^2}$ gives this probability as
>
> $$
> \tfrac12 + \tfrac{2}{\pi} \sum_{k \text{ odd}} \tfrac{1}{k}\, \sin(2\pi k \mu)\, e^{-2\pi^2 k^2 s^2}.
> $$
>
> Higher harmonics die quickly, so the bias is about $\frac{2}{\pi} e^{-2\pi^2 s^2}$ at $\mu = 0.25$: 0.0046 for $s = 0.5$, which gives the 0.987 bits of the table. The bias falls like a Gaussian in $s$, which is why a little more waiting buys a lot of entropy once $s$ passes about 0.3. Averaging the square of the bias over a uniformly distributed $\mu$ gives the Shannon entropy per bit, about $1 - \frac{4}{\pi^2 \ln 2} e^{-4\pi^2 s^2}$. In interviews the key facts are that the variance of the accumulated jitter grows linearly with the sampling interval and that entropy is governed by the quality factor $n\sigma^2/T_0^2 = s^2$, the accumulated jitter variance measured in squared periods.

<Quiz id="q3" />

## Estimating min-entropy from samples {#estimating}

SP 800-90B pairs the designer's claim with a statistical assessment. The developer collects at least 1,000,000 consecutive raw samples, before any conditioning, and also restarts the source 1000 times and collects 1000 samples after each restart, because a source that starts in the same state after every power-up can look random within one run and still repeat across runs.

If the designer claims, with a rationale from the design, that the samples are independent and identically distributed (IID), and the statistical tests find no evidence against that claim in either the sequential data or the restart data, the **most common value** estimate is used. Otherwise ten estimators run and the smallest result counts; they include collision, Markov and compression estimates and four predictors like the one above. The standard warns that the most common value estimate typically overestimates entropy for non-IID samples, as the frequency estimate did on the ring model. For a binary source the result is the smaller of the statistical estimate and the designer's claim.

> [!DEFINITION] Most common value estimate
> For $L$ samples whose most common value occurs with proportion $\hat p$, take the upper end of a 99% confidence interval, $p_u = \min\!\big(1,\; \hat p + 2.576\sqrt{\hat p(1-\hat p)/(L-1)}\big)$, and report $-\log_2 p_u$ bits per sample.

The term under the square root shrinks with $L$, so a small dataset is charged for its uncertainty and cannot claim high entropy by luck.

**Problem.** A binary noise source gives 1,000,000 samples, of which 527,000 are ones. What is its most common value estimate, and how does it compare with $-\log_2 \hat p$?

> [!SOLUTION] Show solution
>
> 1. The most common value is 1, with $\hat p = 527\,000 / 1\,000\,000 = 0.527$.
> 2. The confidence term is
>
>    $$
>    2.576\sqrt{\frac{0.527 \times 0.473}{999\,999}} = 0.001286 .
>    $$
>
> 3. So $p_u = 0.527 + 0.001286 = 0.528286$ and the estimate is $-\log_2 0.528286 = 0.9206$ bits per sample.
> 4. Without the confidence term, $-\log_2 0.527 = 0.9241$. With a million samples the charge for uncertainty is 0.0035 bits, about 0.4% of the estimate.

## Health tests {#health-tests}

A source that passed assessment in the laboratory can fail in the field: a ring stops, a transistor ages, cold shrinks the noise, an attacker interferes. SP 800-90B therefore requires health tests inside the entropy source, on the raw samples before conditioning, because a conditioner makes even a dead source's output look random. **Start-up tests** run the continuous tests over at least 1024 samples before the first output, **continuous tests** run on every sample, and **on-demand tests** repeat the start-up testing when software asks. When a failure persists, the source must stop producing output.

The standard approves two continuous tests and lets designers add their own. Both are tuned by the claimed min-entropy per sample $H$ and a false-alarm probability $\alpha$, recommended to lie between $2^{-20}$ and $2^{-40}$. Figure 5 shows how each reads the stream.

**The repetition count test (RCT)** detects a source stuck on one value. If every value has probability at most $2^{-H}$, a given run of $C$ identical samples occurs with probability at most $2^{-H(C-1)}$. The cutoff is the smallest $C$ with $2^{-H(C-1)} \le \alpha$:

$$
C = 1 + \left\lceil \frac{-\log_2 \alpha}{H} \right\rceil .
$$

The test counts the length of the current run of identical samples and raises an alarm when the run reaches $C$. For a binary source with $H = 0.5$ and $\alpha = 2^{-20}$, $C = 1 + \lceil 20/0.5 \rceil = 41$, so 41 equal bits in a row are an alarm. The standard's own example, $H = 2$, gives $1 + 20/2 = 11$. The test catches only total failures: the standard notes that a source assessed at 8 bits per sample, with $\alpha = 2^{-40}$ and so a cutoff of 6, could lose half its entropy and the test would still need about a million samples to notice.

**The adaptive proportion test (APT)** detects a large loss of entropy. It takes a window of $W$ samples, 1024 for a binary source and 512 otherwise, notes the first sample $A$, and counts the number $B$ of samples in the window equal to $A$, including $A$ itself. It raises an alarm when $B$ reaches

$$
C = 1 + \mathrm{CRITBINOM}\big(W,\, 2^{-H},\, 1-\alpha\big),
$$

where $\mathrm{CRITBINOM}(W, p, q)$ is the smallest $k$ for which a binomial count with $W$ trials and success probability $p$ is at most $k$ with probability at least $q$. For $H = 0.5$ each sample matches $A$ with probability at most $2^{-0.5} = 0.707$, so a healthy window has about 724 matches, and the cutoff is 793.

![Top: twelve bits drawn as boxes, with the length of the current run of equal bits written above each box. The count grows along a run and restarts at 1 when the bit changes; a run that reaches C = 41 raises an alarm. Bottom: a window of W = 1024 samples whose first sample is A; B counts the samples in the window equal to A, and the test raises an alarm if B reaches 793 for H = 0.5, then starts a new window.](figures/health-tests.svg)

*Figure 5. The two approved continuous health tests on a binary stream with claimed min-entropy 0.5 per bit.*

The program computes both cutoffs for $\alpha = 2^{-20}$ (the constant `LA = 20` in the code), reproduces the standard's table of APT cutoffs, and runs the tests on simulated sources of 100,000 bits. It adds a designer's test, a Markov test, which counts how often a bit differs from the one before it in each window of 1024 and alarms when that count is improbably high or low for a fair coin. The sources are the healthy ring at $s = 0.5$, the same ring stopping at sample 50,000 so that every later bit is 1, a ring whose output is high for 80% of each period, and two rings locked to an injected signal, which the next section explains.

```python id="health-core"
def rct_cutoff(H):                            # C = 1 + ceil(-log2(alpha) / H)
    return 1 + math.ceil(LA / H)


def apt_cutoff(H, W):                         # C = 1 + CRITBINOM(W, 2^-H, 1 - alpha)
    p, cdf = 2.0 ** -H, 0.0
    for k in range(W + 1):
        cdf += math.exp(math.lgamma(W + 1) - math.lgamma(k + 1) - math.lgamma(W - k + 1)
                        + k * math.log(p) + (W - k) * math.log1p(-p))
        if cdf >= 1 - 2.0 ** -LA:
            return 1 + k


def rct(bits, C):                             # first sample index of an alarm, or None
    a, b = bits[0], 1
    for i in range(1, len(bits)):
        if bits[i] == a:
            b += 1
            if b >= C:
                return i
        else:
            a, b = bits[i], 1
    return None


def apt(bits, C, W=1024):                     # B counts copies of a window's first sample
    for s in range(0, len(bits) - W + 1, W):
        B = np.cumsum(bits[s:s + W] == bits[s])
        if B[-1] >= C:
            return s + int(np.argmax(B >= C))
    return None
```

<details><summary>Full program</summary>

```python title="health.py"
# SP 800-90B health tests (repetition count, adaptive proportion) and a Markov
# test, run on four simulated sources. alpha = 2^-20 for every cutoff.
import math
import numpy as np

LA = 20                                       # -log2(alpha): alpha = 2^-20


def rct_cutoff(H):                            # C = 1 + ceil(-log2(alpha) / H)
    return 1 + math.ceil(LA / H)


def apt_cutoff(H, W):                         # C = 1 + CRITBINOM(W, 2^-H, 1 - alpha)
    p, cdf = 2.0 ** -H, 0.0
    for k in range(W + 1):
        cdf += math.exp(math.lgamma(W + 1) - math.lgamma(k + 1) - math.lgamma(W - k + 1)
                        + k * math.log(p) + (W - k) * math.log1p(-p))
        if cdf >= 1 - 2.0 ** -LA:
            return 1 + k


def rct(bits, C):                             # first sample index of an alarm, or None
    a, b = bits[0], 1
    for i in range(1, len(bits)):
        if bits[i] == a:
            b += 1
            if b >= C:
                return i
        else:
            a, b = bits[i], 1
    return None


def apt(bits, C, W=1024):                     # B counts copies of a window's first sample
    for s in range(0, len(bits) - W + 1, W):
        B = np.cumsum(bits[s:s + W] == bits[s])
        if B[-1] >= C:
            return s + int(np.argmax(B >= C))
    return None


def markov(bits, W=1024):                     # changes between neighbours, both tails
    hi = apt_cutoff(1, W)                     # each binomial(W, 1/2) tail at most alpha
    for s in range(0, len(bits) - W, W):
        c = int(np.sum(bits[s + 1:s + W + 1] != bits[s:s + W]))
        if c >= hi or c <= W - hi:
            return s + W
    return None


def ring(s, n=100_000, drift=0.3, duty=0.5, start=0.05):
    rng = np.random.default_rng(2026)        # fixed seed: the same bits every run
    phase = (start + np.cumsum(drift + rng.normal(0, s, n))) % 1.0
    return (phase < duty).astype(np.int64)


H = 0.5                                       # the designer's claimed min-entropy per bit
C_rct, C_apt = rct_cutoff(H), apt_cutoff(H, 1024)
print(f"claimed H = {H}: RCT cutoff {C_rct}, APT cutoff {C_apt} of 1024")
print("Table 2 check, binary W = 1024:", [apt_cutoff(h, 1024) for h in (0.2, 0.4, 0.6, 0.8, 1)])
print("Table 2 check, non-binary W = 512:", [apt_cutoff(h, 512) for h in (0.5, 1, 2, 4, 8)])
healthy = ring(0.5)
stuck = healthy.copy()
stuck[50_000:] = 1                            # the ring stops at sample 50000
sources = {"healthy": healthy, "stuck at 1": stuck,
           "duty 80%": ring(0.5, duty=0.8), "locked 0.3": ring(0.0),
           "locked 0.25": ring(0.0, drift=0.25)}
print(f"{'source':12s}{'ones':>7s}{'RCT':>9s}{'APT':>9s}{'Markov':>9s}")
for name, b in sources.items():
    r = [rct(b, C_rct), apt(b, C_apt), markov(b)]
    print(f"{name:12s}{b.mean():7.3f}" + "".join(f"{'-' if x is None else x:>9}" for x in r))
```

</details>

```text output-of="health.py"
claimed H = 0.5: RCT cutoff 41, APT cutoff 793 of 1024
Table 2 check, binary W = 1024: [941, 840, 748, 664, 589]
Table 2 check, non-binary W = 512: [410, 311, 177, 62, 13]
source         ones      RCT      APT   Markov
healthy       0.499        -        -        -
stuck at 1    0.749    50040    50968    50176
duty 80%      0.800    29386     2026     1024
locked 0.3    0.500        -        -     1024
locked 0.25   0.500        -        -        -
```

The computed cutoffs match the table in SP 800-90B, from 941 at $H = 0.2$ to 589 at $H = 1$ for binary windows. Each column gives the sample index of the first alarm, or a dash. The stuck source trips the RCT at sample 50,040, when its run of ones reaches 41, and the APT in the first window that starts after the failure, when the count reaches 793. The 80% source trips the APT in its second window and the Markov test at once, since a biased stream changes value less often than a fair one. The RCT catches it only when a run of 41 ones happens by chance, with probability $0.8^{40} = 1.3 \times 10^{-4}$ for each run of ones.

The healthy source stays far from the cutoffs because the claimed $H = 0.5$ is conservative: the model gives 0.987 bits per sample. Over a device's lifetime, events of probability $2^{-20}$ still happen, so the standard lets a design treat an isolated alarm as an intermittent failure, provided a persistent failure still stops the source.

<Quiz id="q4" />

## Frequency injection: taking the noise away {#frequency-injection}

In 2009, Markettos and Moore showed that ring-oscillator TRNGs can be silenced from outside the chip (CHES). The **threat model** is an attacker with access to the device's power supply, such as a smart card in a modified reader or the power rail inside a payment terminal. No fault, code or knowledge of the design is needed.

The **mechanism** is injection locking. An oscillator driven by a periodic signal close to its natural frequency, or to a rational multiple of it, falls into step with the signal. A sinusoid on the supply modulates every inverter's delay at once; once the rings lock, their phase follows the injected signal, and the remaining jitter is the signal generator's, common to every ring. A TRNG that extracts entropy from timing differences then measures something the attacker controls.

The **results** were measured on real products. On a secure microcontroller that builds 64-bit keys from its TRNG, a 1.8 MHz sinusoid of 500 mV peak to peak on the 5 V supply, within the chip's operating range, made the output visibly periodic and reduced the likely keys from $2^{64}$ to under 3300, with no fault reported. For the 32-bit unpredictable number an ATM sends in an EMV payment, the same reduction leaves about 225 values. An attacker who records 13 transactions with a victim's card and then makes 13 attempts succeeds with probability $1 - (1 - 13/225)^{13} = 0.54$. They also attacked a 2004 EMV payment card.

The model shows why the standard tests miss this. A locked ring advances by the same phase every sample, so its output is periodic and has zero entropy. The ring locked at a drift of 0.3 period repeats the 10 bits `1001001101`, which change value 6 times in 10 and trip the Markov test. The ring locked at 0.25 repeats `1001`: no run is longer than two, so the RCT passes; each window holds 512 ones, so the APT passes; and it changes value exactly half the time, so the Markov test passes. A stream with no entropy passes all three tests.

Each health test catches the failure it was designed for, and none can show that entropy is present. Good designs add tests derived from their stochastic model. A jitter source can measure the jitter itself, for example by counting ring periods between samples and checking that the count varies as much as the model predicts; a locked ring fails at once. OpenTitan's entropy source runs the two standard tests, a Markov test, a bucket test for correlation between its noise channels, and a test that firmware defines.

The **defences** Markettos and Moore proposed act on the coupling and the oscillator. Filtering and regulating the supply, best with an on-chip regulator, keeps the injected signal away from the rings. Rings with balanced transistors and identical taps lock less easily, since a supply signal pushes all stages equally and cancels unless the ring is asymmetric, and differential rings reject supply noise. A device can refuse to run at frequencies known to lock it, and a protocol can limit the number of attempts. The costs are area and power for regulators and filters, and more transistors for differential rings. An attacker inside the supply chain needs no access at all: a [dopant-level hardware Trojan](/hardware-trojans#taxonomy) can cut a generator's entropy while its self-test still passes.

<Quiz id="q5" />

## Conditioning {#conditioning}

Raw samples rarely carry a full bit of min-entropy per bit. A **conditioner** compresses $n_{in}$ raw bits containing $h_{in}$ bits of min-entropy into $n_{out}$ bits closer to full entropy. It cannot create entropy: $h_{out}$ never exceeds $h_{in}$ or $n_{out}$.

SP 800-90B lists **vetted conditioning components**, whose output entropy is computed by formula: HMAC with an approved hash, CMAC with AES, CBC-MAC with AES (approved only for this use), any approved hash function, and the derivation functions Hash_df and Block_Cipher_df of SP 800-90A. Any other conditioner, such as an XOR tree or an LFSR, must have its output assessed statistically, and its credit is capped below the output length.

For a vetted conditioner with output length $n_{out}$ and narrowest internal width $n_w$, let $n = \min(n_{out}, n_w)$. The standard computes

$$
\begin{aligned}
P_{high} &= 2^{-h_{in}}, \quad
P_{low} = \frac{1 - P_{high}}{2^{n_{in}} - 1},\\
\psi &= 2^{n_{in} - n} P_{low} + P_{high},\\
U &= 2^{n_{in} - n} + \sqrt{2n\, 2^{n_{in} - n} \ln 2},\\
h_{out} &= -\log_2 \max(\psi,\; U P_{low}).
\end{aligned}
$$

Here $P_{high}$ is the probability of the most likely input and $P_{low}$ the probability of each other input, the worst case that $h_{in}$ allows. The output that the most likely input lands on collects about $\psi$: that input plus its share, about $2^{n_{in}-n}$, of the other inputs. $U$ bounds how many inputs a random-looking function sends to its busiest output, so $U P_{low}$ bounds that output's probability. The program evaluates both for SHA-256, where $n = 256$.

```python title="cond.py"
# SP 800-90B Output_Entropy for a vetted conditioner (SHA-256: n_out = nw = 256).
# Each term is kept as 2^-n * (1 + x) and log1p(x) keeps tiny losses visible.
import math
from fractions import Fraction as F

def deficit(n_in, h_in, n=256):             # n - h_out, in bits
    p_low = (1 - F(1, 2 ** h_in)) / (2 ** n_in - 1)
    psi = 2 ** (n_in - n) * p_low + F(1, 2 ** h_in)          # times 2^n below
    u = 1 + math.sqrt(2 * n * math.log(2) / 2 ** (n_in - n))  # U / 2^(n_in - n)
    log_psi = math.log1p(float(psi * 2 ** n - 1))
    log_omega = math.log(u) + math.log1p(float(p_low * 2 ** n_in - 1))
    return max(log_psi, log_omega) / math.log(2)

for n_in, h_in in [(256, 256), (512, 128), (512, 256), (512, 320)]:
    d = deficit(n_in, h_in)
    print(f"n_in = {n_in}, h_in = {h_in}: h_out = 256 - {d:.3g} = {256 - d:.3f}")
```

```text output-of="cond.py"
n_in = 256, h_in = 256: h_out = 256 - 4.31 = 251.690
n_in = 512, h_in = 128: h_out = 256 - 128 = 128.000
n_in = 512, h_in = 256: h_out = 256 - 1 = 255.000
n_in = 512, h_in = 320: h_out = 256 - 7.82e-20 = 256.000
```

Hashing 256 perfectly random bits into 256 bits is credited with only 251.690 bits, because a hash is not a permutation: some outputs have several preimages. With 512 input bits the output entropy is close to $\min(h_{in}, 256)$, but 256 bits of input entropy still give 255, one short. With 320 bits, 64 more than the output length, the shortfall falls to $7.82 \times 10^{-20}$ bits.

SP 800-90C calls a bit string **full entropy** when its entropy per bit is at least $1 - \varepsilon$ with $\varepsilon \le 2^{-32}$. A shortfall of 1 bit in 256 is $\varepsilon = 1/256$, far too large; the shortfall at 320 is far below $2^{-32}$. SP 800-90C adds a safety margin above that point and sets the rule that $s$ bits of full entropy can be extracted when at least $s + 64$ bits of fresh entropy go in.

> [!DEEPER] Going deeper
> Before cryptographic conditioners became standard, TRNGs used arithmetic correctors. The von Neumann corrector reads bits in pairs, outputs 0 for the pair 01 and 1 for 10, and discards 00 and 11. If the bits are independent with the same bias, 01 and 10 are equally likely and the output is unbiased, at a cost of at least three quarters of the bits: a pair produces output with probability $2p(1-p)$, at most one half. Independence is essential. On the locked stream `1001 1001 ...` the pairs are 10 and 01 in turn, so the corrector outputs a perfectly balanced, perfectly predictable 1010. XOR of two independent bits with biases $\epsilon_1$ and $\epsilon_2$ away from one half has bias $2\epsilon_1\epsilon_2$, so XORing rings reduces bias quickly, again only if the rings are independent, which injection locking breaks. An LFSR or hash on the output hides a failure completely: Markettos and Moore note that when the entropy is removed, a whitened TRNG falls back to the repeating sequence of its whitening function. This is why health tests must run before conditioning.

<Quiz id="q6" />

## Deterministic random bit generators {#drbg}

A memory-encryption engine may want millions of bits per second, far beyond a ring oscillator. SP 800-90A revision 1 specifies three DRBGs: Hash_DRBG, HMAC_DRBG and CTR_DRBG, built on AES. HMAC_DRBG is the simplest to read. With SHA-256 its state is a 256-bit key $K$, a 256-bit value $V$ and a counter of requests since the last reseed.

- **Instantiate**: set $K$ to 32 zero bytes and $V$ to 32 bytes of 0x01, then mix the seed (entropy input, nonce and an optional personalization string) into both with the update function.
- **Update** with data $d$: $K = \mathrm{HMAC}(K, V \Vert 0x00 \Vert d)$ and $V = \mathrm{HMAC}(K, V)$, and if $d$ is not empty, the same again with the separator byte 0x01 instead of 0x00 for the second round.
- **Generate**: repeat $V = \mathrm{HMAC}(K, V)$ and output each $V$ until enough bits are produced, then run update once more.
- **Reseed**: update with fresh entropy and reset the counter.

```python id="drbg-core"
def H(key, msg):
    return hmac.new(key, msg, hashlib.sha256).digest()


class HmacDrbg:
    def __init__(self, entropy, nonce, pers=b""):
        self.K, self.V = b"\x00" * 32, b"\x01" * 32
        self.update(entropy + nonce + pers)
        self.count = 1

    def update(self, data=b""):
        self.K = H(self.K, self.V + b"\x00" + data)
        self.V = H(self.K, self.V)
        if data:
            self.K = H(self.K, self.V + b"\x01" + data)
            self.V = H(self.K, self.V)

    def generate(self, nbytes, extra=b""):
        if extra:
            self.update(extra)
        out = b""
        while len(out) < nbytes:
            self.V = H(self.K, self.V)
            out += self.V
        self.update(extra)                    # new K and V: old outputs stay secret
        self.count += 1
        return out[:nbytes]
```

<details><summary>Full program</summary>

```python title="hmac_drbg.py"
# HMAC_DRBG with SHA-256 as SP 800-90A specifies it, checked against a NIST example.
import hashlib
import hmac


def H(key, msg):
    return hmac.new(key, msg, hashlib.sha256).digest()


class HmacDrbg:
    def __init__(self, entropy, nonce, pers=b""):
        self.K, self.V = b"\x00" * 32, b"\x01" * 32
        self.update(entropy + nonce + pers)
        self.count = 1

    def update(self, data=b""):
        self.K = H(self.K, self.V + b"\x00" + data)
        self.V = H(self.K, self.V)
        if data:
            self.K = H(self.K, self.V + b"\x01" + data)
            self.V = H(self.K, self.V)

    def reseed(self, entropy, extra=b""):
        self.update(entropy + extra)
        self.count = 1

    def generate(self, nbytes, extra=b""):
        if self.count > 2 ** 48 or nbytes * 8 > 2 ** 19:
            raise ValueError("reseed required or request too long")
        if extra:
            self.update(extra)
        out = b""
        while len(out) < nbytes:
            self.V = H(self.K, self.V)
            out += self.V
        self.update(extra)                    # new K and V: old outputs stay secret
        self.count += 1
        return out[:nbytes]


# NIST CAVP example vector: HMAC_DRBG, SHA-256, no prediction resistance, no reseed,
# COUNT = 0. Instantiate, generate 1024 bits twice; the second output is published.
X = bytes.fromhex
entropy = X("ca851911349384bffe89de1cbdc46e68"
            "31e44d34a4fb935ee285dd14b71a7488")
nonce = X("659ba96c601dc69fc902940805ec0ca8")
expected = X("e528e9abf2dece54d47c7e75e5fe302149f817ea9fb4bee6f4199697d04d5b89"
             "d54fbb978a15b5c443c9ec21036d2460b6f73ebad0dc2aba6e624abf07745bc1"
             "07694bb7547bb0995f70de25d6b29e2d3011bb19d27676c07162c8b5ccde0668"
             "961df86803482cb37ed6d5c0bb8d50cf1f50d476aa0458bdaba806f48be9dcb8")
d = HmacDrbg(entropy, nonce)
d.generate(128)
print("NIST example, second 1024-bit output matches:", d.generate(128) == expected)

a, b = HmacDrbg(entropy, nonce), HmacDrbg(entropy, nonce)
print("same seed, same first 16 bytes:", a.generate(16) == b.generate(16))
b.reseed(bytes(range(32)))
print("after b reseeds, next 16 bytes equal:", a.generate(16) == b.generate(16))
```

</details>

```text output-of="hmac_drbg.py"
NIST example, second 1024-bit output matches: True
same seed, same first 16 bytes: True
after b reseeds, next 16 bytes equal: False
```

The generator reproduces NIST's published 1024-bit example output exactly. Two instances with the same seed produce the same bytes, and a reseed with fresh entropy separates the streams.

The update at the end of every generate call gives **backtracking resistance**: an attacker who reads $K$ and $V$ cannot recompute earlier outputs, because the update replaced the state with HMAC outputs that cannot be inverted. **Prediction resistance**, the other direction, needs fresh entropy: whoever holds the state can compute every later output until a reseed. SP 800-90A limits HMAC_DRBG and CTR_DRBG to $2^{48}$ generate requests between reseeds and $2^{19}$ bits per request.

SP 800-90C requires at least $3s/2$ bits of min-entropy to instantiate a DRBG at security strength $s$ from an entropy source, 384 bits for $s = 256$. Its four constructions are RBG1, seeded once from outside; RBG2, which contains an entropy source and may reseed for prediction resistance; RBG3, whose output has full entropy; and RBGC, a tree of DRBGs each seeded by its parent.

x86 and Arm processors offer the chain as instructions. Intel documents a self-timed thermal-noise source at about 3 Gbit/s, an AES-CBC-MAC conditioner that compresses pairs of 256-bit samples into one, and a CTR_DRBG reseeded at least every 511 outputs of 128 bits. `RDSEED` returns conditioned seeds and `RDRAND` returns DRBG output; both clear the carry flag when no value is ready, and software must retry. Arm's FEAT_RNG has `RNDR`, DRBG output, and `RNDRRS`, reseeded just before reading; both return 0 with the flags set to 0b0100 on failure.

> [!DEEPER] Going deeper
> Revision 1 of SP 800-90A (2015) removed a fourth generator, Dual_EC_DRBG. Its output was derived from two elliptic-curve points whose origin was not explained, and in 2007 Shumow and Ferguson showed that whoever knew a secret relation between the two points could predict its future output after seeing a small amount of it. The lesson for hardware is that every constant in a DRBG must be explainable, and that a generator whose internals cannot be inspected, inside a chip or a library, has to be trusted on its designer's word. Operating systems therefore mix hardware output into a software pool with other sources instead of using it directly.

<Quiz id="q7" />

## The RISC-V seed CSR {#seed-csr}

RISC-V's entropy source extension, Zkr, one of the [scalar cryptography extensions](/riscv-security-extensions-map#crypto), gives software an entropy source and leaves the DRBG to software. The interface is one CSR, `seed`, at address 0x015 of the CSR space.

| bits | name | meaning |
|---|---|---|
| 31:30 | OPST | status: BIST (00), WAIT (01), ES16 (10), DEAD (11) |
| 29:24 | reserved | for future use by the specification |
| 23:16 | custom | for custom and experimental use |
| 15:0 | entropy | 16 bits of randomness, only when OPST is ES16 |

Figure 6 shows how the status moves. **ES16** means success, with 16 fresh bits in the low half; reading wipes them and usually moves the status to WAIT, so the same bits are never delivered twice. **WAIT** means not enough entropy has accumulated yet; it is normal and may be more frequent than ES16. **BIST** means a built-in self-test is running, after reset or on demand, and a return to BIST from another state signals a non-fatal health alarm that software should log. **DEAD** is an unrecoverable self-test failure, from a hardware fault, an attack or, very rarely, a false alarm; software must stop using the source and report it. Outside ES16 the entropy field reads 0.

![A state diagram with four states. BIST is entered at reset and leads to WAIT when the self-test passes. WAIT and ES16 alternate: WAIT moves to ES16 when 16 bits of entropy are ready, and a read in ES16 returns the bits and moves back to WAIT. WAIT and ES16 can fall back to BIST, which signals a non-fatal alarm. Any state can move to DEAD, an unrecoverable failure with no exit.](figures/seed-states.svg)

*Figure 6. The states of the seed CSR, after the diagram in the RISC-V specification.*

Four rules complete the interface.

- **Read with a write.** Software reads `seed` with `csrrw rd, seed, x0`. The read-only forms (`csrrs` or `csrrc` with `x0`, and their immediate versions with 0) raise an illegal-instruction exception, because every access consumes entropy. The written value is ignored.
- **Access control.** `seed` is available in M mode only, unless M mode sets `mseccfg.SSEED` (bit 9) for S mode or `mseccfg.USEED` (bit 8) for U mode, in the [`mseccfg` register](/smepmp-machine-mode-lockdown#mseccfg) that Smepmp uses. Accesses from VS and VU modes always trap, so a hypervisor can emulate the source for a guest.
- **Entropy requirement.** 256 bits of ES16 output, conditioned 2 to 1 by a cryptographic function, must give 128 bits of full entropy. Under SP 800-90B that means a min-entropy of at least 192 bits per 256 output bits, a rate of 0.75: the $s + 64$ rule again. For 256-bit security the specification recommends initialising a DRBG from at least 512 bits of the `entropy` field, 32 ES16 words.
- **Virtual sources.** A hypervisor or emulator may implement `seed` with a DRBG of at least 256-bit security seeded from a physical source. It needs no WAIT or BIST and should report DEAD if its host DRBG or entropy source fails and it runs out of seeding material.

> [!REALRUN] On a real machine
> This bare-metal program runs in M mode on QEMU's RISC-V virt machine with Zkr enabled. It polls `seed` 64 times, counts the polls that return ES16, ORs together the upper halves of all results, and then tries the read-only form, which must trap. Its trap handler records `mcause` and skips the instruction.
>
> ```asm id="seed-poll"
> poll:   csrrw a0, seed, x0              # the read must also write
>         srli t1, a0, 30                 # OPST = bits 31:30
>         li   t2, 2                      # 10 = ES16
>         bne  t1, t2, 1f
>         addi s1, s1, 1                  # a0[15:0] holds 16 fresh bits
> 1:      srli t1, a0, 16
>         or   s2, s2, t1
>         addi s0, s0, -1
>         bnez s0, poll
> ```
>
> ```text output-of="seed.S"
> polls that returned ES16: 64 of 64
> bits 31:16 seen (OR of all polls): 0x8000
> read-only csrr of seed: trap, mcause = 2
> ```
>
> Every poll returned ES16 with the reserved and custom bits zero, and the read-only access raised exception cause 2, an illegal instruction. QEMU implements `seed` as a virtual source that draws its bits from the host, so it never reports WAIT or BIST. A driver for real hardware must handle those states, which emulation does not exercise.

<details><summary>Full program</summary>

```asm title="seed.S"
# Polling the Zkr seed CSR in M mode on QEMU's virt machine (no firmware).
# Counts the OPST states over 64 polls, then tries a read-only access.
        .equ UART, 0x10000000
        .equ POLLS, 64

        .option norvc
        .section .text.init
        .globl _start
_start:
        la   t0, trap
        csrw mtvec, t0
        li   s0, POLLS                  # polls left
        li   s1, 0                      # polls that returned ES16
        li   s2, 0                      # OR of bits 31:16 over all polls
poll:   csrrw a0, seed, x0              # the read must also write
        srli t1, a0, 30                 # OPST = bits 31:30
        li   t2, 2                      # 10 = ES16
        bne  t1, t2, 1f
        addi s1, s1, 1                  # a0[15:0] holds 16 fresh bits
1:      srli t1, a0, 16
        or   s2, s2, t1
        addi s0, s0, -1
        bnez s0, poll

        la   a0, m_es16
        call puts
        mv   a1, s1
        call putdec
        la   a0, m_of
        call puts
        li   a1, POLLS
        call putdec
        call newline
        la   a0, m_high
        call puts
        mv   a1, s2
        call puthex
        call newline

        li   s3, 0                      # mcause of a trap, 0 if none
        csrrs a0, seed, x0              # read-only form (csrr): must trap
        la   a0, m_ro
        call puts
        mv   a1, s3
        call putdec
        call newline
        j    pass

        .align 2
trap:   csrr s3, mcause                 # record the cause, skip the instruction
        csrr t0, mepc
        addi t0, t0, 4
        csrw mepc, t0
        mret

puts:                                   # print the string at a0
        li   t0, UART
1:      lbu  t1, 0(a0)
        beqz t1, 2f
        sb   t1, 0(t0)
        addi a0, a0, 1
        j    1b
2:      ret

puthex:                                 # print a1 in hex, no leading zeros
        li   t0, UART
        li   t2, 28
        li   t3, 0
3:      srl  t1, a1, t2
        andi t1, t1, 15
        bnez t1, 4f
        bnez t3, 4f
        bnez t2, 6f
4:      li   t3, 1
        li   t4, 10
        blt  t1, t4, 5f
        addi t1, t1, 'a' - '0' - 10
5:      addi t1, t1, '0'
        sb   t1, 0(t0)
6:      addi t2, t2, -4
        bgez t2, 3b
        ret

putdec:                                 # print a1 in decimal
        li   t0, UART
        li   t2, 1000000000
        li   t3, 0
1:      divu t1, a1, t2
        remu a1, a1, t2
        bnez t1, 2f
        bnez t3, 2f
        li   t4, 1
        beq  t2, t4, 2f
        j    3f
2:      li   t3, 1
        addi t1, t1, '0'
        sb   t1, 0(t0)
3:      li   t4, 10
        divu t2, t2, t4
        bnez t2, 1b
        ret

newline:
        li   t0, UART
        li   t1, '\n'
        sb   t1, 0(t0)
        ret

        .include "exit.S"

        .section .rodata
m_es16: .asciz "polls that returned ES16: "
m_of:   .asciz " of "
m_high: .asciz "bits 31:16 seen (OR of all polls): 0x"
m_ro:   .asciz "read-only csrr of seed: trap, mcause = "
```

</details>

An entropy-source interface lets software see the health status, choose its conditioner and DRBG, and keep the DRBG state under its own protection, while the hardware stays small enough for a microcontroller. The price is that every firmware image and operating system must implement the conditioner and DRBG correctly, which `RDRAND` does in hardware.

<Quiz id="q8" />

## A last exercise: seeding a generator from seed {#last-exercise}

**Problem.** A RISC-V SoC implements Zkr with a source that just meets the specification's min-entropy rate. Boot firmware instantiates HMAC_DRBG with SHA-256 at a security strength of 256 bits and follows SP 800-90C. How many ES16 polls does it need, and how does the answer compare with the specification's recommendation? If the source delivers one ES16 word every 2 µs and returns WAIT in between, how long does seeding take?

> [!SOLUTION] Show solution
>
> 1. SP 800-90C asks for $3s/2$ bits of min-entropy to instantiate at strength $s$:
>
>    $$
>    \tfrac{3}{2} \times 256 = 384 \text{ bits}.
>    $$
>
> 2. At the minimum rate of 0.75 bits of min-entropy per output bit, the raw bits needed are
>
>    $$
>    384 / 0.75 = 512 \text{ bits}.
>    $$
>
> 3. Each ES16 poll delivers 16 bits, so firmware needs $512 / 16 = 32$ successful polls. WAIT results do not count and simply repeat the poll.
> 4. The specification recommends at least 512 bits of `entropy` output, 32 ES16 words, for 256-bit security. At its rate of 0.75 those carry 384 bits of min-entropy, the standard's $3s/2$, so the two rules agree.
> 5. At one ES16 word every 2 µs, 32 words take $32 \times 2 = 64$ µs. After that the DRBG produces output at the speed of SHA-256, and the entropy source is needed again only for reseeding.

The arithmetic rests on its first assumption, that the source really meets its rate. Nothing in the 32 words tells firmware whether it does; only the health tests, the stochastic model and the assessment of raw samples can. The [interview questions for this part](/memory-encryption-and-supply-chain-interview-questions) return to TRNGs together with PUFs and the supply chain.

## Sources {#sources}

- NIST SP 800-90B, entropy sources, Turan et al., 2018.
- NIST SP 800-90A revision 1, deterministic generators, Barker and Kelsey, 2015.
- NIST SP 800-90C, RBG constructions, Barker et al., 2025.
- The RISC-V Instruction Set Manual, Volume I, scalar cryptography chapter (Zkr).
- Markettos and Moore, "The Frequency Injection Attack on Ring-Oscillator-Based True Random Number Generators", CHES 2009.
- Baudet, Lubicz, Micolod and Tassiaux, "On the Security of Oscillator-Based Random Number Generators", Journal of Cryptology, 2011.
- Fischer, "A Closer Look at Security in Random Number Generators Design", COSADE 2012.
- Shumow and Ferguson, "On the Possibility of a Back Door in the NIST SP800-90 Dual Ec Prng", CRYPTO 2007 rump session.
- Intel DRNG Software Implementation Guide, revision 2.1, 2018; Arm Architecture Reference Manual (RNDR, RNDRRS); OpenTitan entropy_src documentation.
