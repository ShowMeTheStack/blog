---
title: "Testing for Timing Leaks: Welch's t-test, dudect and What a Pass Means"
slug: "testing-for-timing-leaks-welch-and-dudect"
date: "2026-12-23"
updated: "2026-12-23"
description: "A timing leak test runs code on two classes of input and asks whether the running times differ by more than chance. This chapter derives Welch's t statistic and its threshold, follows the dudect method step by step on a simulated compare, and works out how many measurements a leak needs and what a passing test does not prove."
tags: [hardware-security, timing-side-channel, constant-time, leakage-detection, welch-t-test, dudect, statistics]
series: "hardware-security"
series_order: 74
teaches: [hws-welch-t-test, hws-fixed-vs-random-classes, hws-dudect-method, hws-false-positives-and-power]
mentions: [hws-constant-time-rules, hws-measurement-noise-and-repetition]
prerequisites: [constant-time-programming]
merged_from: []
---

The [constant-time rules](/constant-time-programming#rules) say what code must avoid: branches on secrets, memory addresses computed from secrets, and instructions whose latency depends on their operands. Following the rules in the source code does not guarantee that the compiled program runs in constant time on a given processor. A compiler can turn a masked select back into a branch ([as clang does on RISC-V](/constant-time-programming#compilers)), and a processor can have a multiplier that finishes early when an operand is small. A timing leak test checks the finished program on the machine it runs on. It runs the code many times on two kinds of input, times every run, and asks whether the two sets of times could have come from the same distribution.

This chapter builds that test. It derives Welch's $t$ statistic, explains where the usual threshold of 4.5 comes from and how often it raises a false alarm, and follows dudect, the method Reparaz, Balasch and Verbauwhede published at DATE 2017, through its steps: two input classes, cropping, higher-order tests and the number of measurements a leak needs. It ends with what a passing test does and does not tell you. All timings in the chapter come from a simulated 16-byte compare with stated noise; no real machine is measured.

**Prerequisites:** [Constant-time programming](/constant-time-programming) for the rules being tested, and [measurement noise](/timing-as-a-signal-and-cycle-counters#noise) for why repeated timings of the same code differ.

## Two classes of inputs {#classes}

A leak test does not try to recover a secret. It asks a weaker question that is easier to answer: does the running time depend on the input at all? If it does, an attacker may be able to turn that dependence into information about a secret. If a careful test finds no dependence, an attack that watches the total running time has nothing to work with.

To ask the question, the tester sorts the measurements into two classes of input and compares the timing distributions of the two classes. The **null hypothesis** is that the two distributions are the same, so that any difference in the measurements is chance. The usual split is **fixed versus random**. Every call in the fixed class gets one constant input, and every call in the random class gets a fresh, uniformly random input. If the time depends on the input in almost any way, the fixed input will take a different time on average from a random one. The tester does not have to guess where a leak might be, so the test is called *non-specific*. A *specific* test splits the measurements by one predicted internal value, such as one bit of a key byte. It can find that one leak with fewer measurements, but it is blind to every leak it was not designed for.

The running example is a function that checks a 16-byte authentication tag against a stored secret, as a server does when it verifies a message authentication code. The stored secret is the bytes 0, 1, 2 and so on up to 15. The leaky version compares byte by byte and returns at the first difference. The simulation charges each call 100 cycles plus 4 cycles for every byte compared, adds Gaussian noise with a standard deviation of 20 cycles, and in 1% of calls adds an interrupt of 2000 to 6000 cycles, as in the noise model of the [timing chapter](/timing-as-a-signal-and-cycle-counters#noise). The constant-time version always reads all 16 bytes.

The choice of fixed input decides how large the difference is. Figure 1 shows two choices.

- **Fixed input equal to the secret.** Every fixed call compares all 16 bytes and takes $100 + 4 \times 16 = 164$ cycles. A random input almost always differs in the first byte and takes $100 + 4 = 104$ cycles. The gap of 60 cycles is plain to see. This is a white-box choice: the tester knows the secret, as a developer testing their own code does.
- **Fixed input of 16 zero bytes.** The first byte matches the secret's 0 and the second does not, so a fixed call compares 2 bytes and takes 108 cycles. A random input matches the first byte with probability $1/256$, so on average a random call compares 1.0039 bytes and takes about 104.016 cycles. The gap of about 4 cycles sits under 20 cycles of noise, and the two histograms nearly coincide. This is the black-box choice, the one an outside evaluator can make.

![Two histograms of simulated call times of the leaky compare, 20000 calls each, from 40 to 240 cycles. Left, the fixed input equals the secret: the fixed class (red) peaks near 164 cycles and the random class (grey) near 104, clearly apart. Right, the fixed input is 16 zero bytes: the fixed class peaks near 108 and the random class near 104, and the two histograms overlap almost completely.](figures/hist.svg)

*Figure 1. The same leaky compare with two choices of fixed input. The leak is real in both panels, but only the left one is visible by eye.*

A good tester runs several fixed values, each chosen to drive the code into a special case: an input equal to the secret where that is known, an all-zero input, an input of all 1 bits, and for arithmetic code an operand with few 1 bits, since some multipliers finish early on such operands.

The order of the measurements matters as much as the inputs. If all fixed calls ran first and all random calls afterwards, anything that changes slowly on the machine, such as the clock frequency, the cache contents or a background job, would appear as a difference between the classes. The test therefore chooses the class of each call with a fresh random bit and prepares every input before the timing starts, so that slow changes affect both classes alike, as [the measurement protocol](/timing-as-a-signal-and-cycle-counters#protocol) also asks. Coron, Naccache and Kocher, who introduced leakage detection tests in 2000 (Financial Cryptography), already proposed interleaving the two classes; dudect randomises the order. The section on [measurement order](#order) shows what happens without it.

## Welch's t statistic {#welch}

The test needs one number that says how surprising the difference between the classes is, compared with the noise. Welch's $t$ statistic is the difference between the two class means, measured in units of its own standard error.

Suppose the fixed class has $n_F$ measurements with mean $\bar x_F$ and sample variance $s_F^2$, and the random class has $n_R$, $\bar x_R$ and $s_R^2$, where the sample variance of $n$ values is

$$
s^2 = \frac{1}{n-1}\sum_{i=1}^{n} (x_i - \bar x)^2 .
$$

A mean is itself a random quantity. The mean of $n$ independent measurements whose variance is $\sigma^2$ has variance $\sigma^2/n$, so its spread shrinks as $1/\sqrt{n}$. The two classes are measured independently, so the variance of the difference of their means is the sum of the two variances. Replacing each unknown $\sigma^2$ by its estimate $s^2$ gives the standard error of the difference, and dividing the difference by it gives the statistic.

> [!DEFINITION] Welch's t statistic
> $$
> t = \frac{\bar x_F - \bar x_R}{\sqrt{s_F^2/n_F + s_R^2/n_R}}
> $$
> Under the null hypothesis, and for large samples, $t$ follows the standard normal distribution, with mean 0 and standard deviation 1.

**A worked example.** Five calls of each class took these numbers of cycles.

| Class | Times (cycles) | Mean | Squared deviations | $s^2$ |
|---|---|---|---|---|
| fixed | 103, 97, 101, 99, 100 | 100 | 9, 9, 1, 1, 0 | $20/4 = 5$ |
| random | 106, 98, 110, 102, 94 | 102 | 16, 16, 64, 0, 64 | $160/4 = 40$ |

$$
\begin{aligned}
t &= \frac{100 - 102}{\sqrt{5/5 + 40/5}} \\
  &= \frac{-2}{\sqrt{1 + 8}} = \frac{-2}{3} \approx -0.667
\end{aligned}
$$

The gap of 2 cycles is two thirds of a standard error, which chance produces all the time, so five calls per class cannot tell the classes apart. With the same means and variances measured over 1000 calls per class, the standard error falls to $\sqrt{5/1000 + 40/1000} = 0.212$ cycles and $t = -9.43$. The same gap is now more than nine standard errors. This is how a leak test finds differences far smaller than the noise: the noise in a mean shrinks with $\sqrt{n}$, and the gap does not.

**Degrees of freedom.** Student's original $t$-test assumes that both classes have the same variance and pools the two estimates. Welch (Biometrika, 1947) dropped that assumption, which matters here because a leaky function often changes the spread of its times as well as their mean. Without pooling, $t$ follows a Student $t$ distribution only approximately, with the Welch-Satterthwaite degrees of freedom

$$
\nu = \frac{\big(s_F^2/n_F + s_R^2/n_R\big)^2}{\dfrac{(s_F^2/n_F)^2}{n_F - 1} + \dfrac{(s_R^2/n_R)^2}{n_R - 1}} .
$$

In the example $\nu = (1 + 8)^2 / (1^2/4 + 8^2/4) = 81/16.25 = 4.98$. It lies between 4, one less than the size of a class, and 8, the pooled value $5 + 5 - 2$, and it sits near 4 because the noisier class dominates the standard error. With thousands of measurements $\nu$ is in the thousands and the $t$ distribution cannot be told apart from the standard normal, so leak tests compare $|t|$ with a fixed threshold and ignore $\nu$.

The program computes both quantities by hand and compares them with SciPy's Welch test and with Student's pooled test.

```python title="welch.py"
import numpy as np
from scipy import stats

fixed = np.array([103, 97, 101, 99, 100])       # cycles, fixed-input class
rand = np.array([106, 98, 110, 102, 94])        # cycles, random-input class


def welch(a, b):
    va, vb = a.var(ddof=1) / len(a), b.var(ddof=1) / len(b)   # squared standard errors
    t = (a.mean() - b.mean()) / np.sqrt(va + vb)
    df = (va + vb) ** 2 / (va ** 2 / (len(a) - 1) + vb ** 2 / (len(b) - 1))
    return t, df


t, df = welch(fixed, rand)
print(f"means {fixed.mean():.1f} and {rand.mean():.1f}, "
      f"variances {fixed.var(ddof=1):.1f} and {rand.var(ddof=1):.1f}")
print(f"by hand: t = {t:.3f} with {df:.2f} degrees of freedom")
r = stats.ttest_ind(fixed, rand, equal_var=False)
print(f"scipy:   t = {r.statistic:.3f}, two-sided p = {r.pvalue:.3f}")
s = stats.ttest_ind(fixed, rand, equal_var=True)
print(f"Student: t = {s.statistic:.3f}, two-sided p = {s.pvalue:.3f} (8 degrees of freedom)")
t1000 = (100 - 102) / np.sqrt(5 / 1000 + 40 / 1000)
print(f"same means and variances, 1000 per class: t = {t1000:.2f}")
```

```text id="welch-out" output-of="welch"
means 100.0 and 102.0, variances 5.0 and 40.0
by hand: t = -0.667 with 4.98 degrees of freedom
scipy:   t = -0.667, two-sided p = 0.535
Student: t = -0.667, two-sided p = 0.524 (8 degrees of freedom)
same means and variances, 1000 per class: t = -9.43
```

With equal class sizes, Student's pooled statistic equals Welch's: the pooled variance is $(4 \times 5 + 4 \times 40)/8 = 22.5$, and $\sqrt{22.5 \times (1/5 + 1/5)} = 3$ is the same standard error. Only the degrees of freedom, and with them the $p$-value, differ. With unequal sizes and unequal variances the two statistics part ways, and only Welch's keeps its false-alarm rate.

> [!DEEPER] Going deeper
> **Welch's test with very unequal classes.** Take a fixed class of 100 calls with variance 400 and a random class of 1000 calls with variance 100, and no leak. The true squared standard error of the difference is $400/100 + 100/1000 = 4.1$. The pooled variance is $(99 \times 400 + 999 \times 100)/1098 = 127.0$, which gives a squared standard error of $127.0 \times (1/100 + 1/1000) = 1.40$, far too small. Student's statistic is then Welch's times $\sqrt{4.1/1.40} = 1.71$, and it crosses 4.5 whenever a standard normal variable crosses $4.5/1.71 = 2.63$, in 0.86% of experiments instead of 0.00068%. dudect draws a random class for every call, so its class sizes are close to equal, but Welch's statistic is the safe default.
>
> **Means and variances in one pass.** A test that runs for hours cannot keep every measurement. Welford's method keeps, for each class, the count $n$, the running mean $m$ and the running sum of squared deviations $M_2$. For each new value $x$ it sets $n \leftarrow n + 1$, $\delta = x - m$, $m \leftarrow m + \delta/n$ and $M_2 \leftarrow M_2 + \delta\,(x - m)$, using the new $m$ in the last step; the sample variance is $M_2/(n-1)$. For the values 103, 97 and 101 the means are 103, 100 and 100.333, $M_2$ goes from 0 to 18 to 18.667, and the variance is $18.667/2 = 9.333$, the same as the two-pass formula. Unlike the textbook form $\sum x^2 - n\bar x^2$, Welford's update does not subtract two large, nearly equal numbers, which matters for cycle counts in the millions.

<Quiz id="q1" />

## The threshold 4.5 and false alarms {#threshold}

When the two classes do not differ, $t$ for large samples is a standard normal variable. It lands near 0, and its absolute value exceeds 1.96 in 5% of experiments (Figure 2). A test at the 5% level used in many textbooks would therefore report one in every twenty constant-time functions as leaky. Leak tests use a far stricter threshold, $|t| > 4.5$, the value in the Test Vector Leakage Assessment (TVLA) methodology of Goodwill, Jun, Jaffe and Rohatgi (2011), which the dudect paper also uses. With $Q(z)$ the probability that a standard normal variable exceeds $z$, the false-alarm rate of one test is

$$
P(|t| > 4.5) = 2\,Q(4.5) \approx 6.8 \times 10^{-6} ,
$$

about one false alarm in 147000 tests of code that does not leak.

![The standard normal curve from -6 to 6. The tails beyond -1.96 and 1.96 are shaded and labelled 2.5% each. Dashed red lines at -4.5 and 4.5 mark the threshold; the area beyond them is too small to see.](figures/null.svg)

*Figure 2. The distribution of t when nothing leaks. The 5% tails begin at 1.96; at 4.5 almost nothing is left.*

There are three reasons for the strict threshold.

1. **Many tests at once.** TVLA tests each of thousands of time points in a power trace, and dudect runs 102 tests on the same timings and reports the largest. If $m$ independent tests each raise a false alarm with probability $p$, the chance of at least one false alarm is $1 - (1-p)^m$, which is at most $mp$. For 102 tests at 4.5 that is at most $102 \times 6.8 \times 10^{-6} = 6.9 \times 10^{-4}$. At 1.96 it would be $1 - 0.95^{102} = 0.995$, a near-certain false alarm. The tests on one data set are correlated, so the true rate is lower than this bound.
2. **Many looks.** A test is usually watched while measurements accumulate and stopped when it crosses the threshold. Every look is another chance for a false alarm.
3. **Small samples.** With few measurements $t$ follows a Student distribution whose tails are heavier than the normal's. With 5 degrees of freedom the chance of $|t| > 4.5$ is about a thousand times the normal value, which is one reason dudect gives no verdict before it has 10000 measurements.

The program below checks the first and third points with the normal and Student distributions and the second with a simulation: 1000 experiments on two identical classes of 5000 calls each, with $t$ computed after every 50 calls per class.

<details><summary>Full program</summary>

```python title="null_rate.py"
import numpy as np
from scipy.stats import norm, t as tdist

for c in (1.96, 4.5, 10):
    print(f"P(|t| > {c}) for large samples: {2 * norm.sf(c):.2e}")
for df in (5, 10, 30):
    print(f"P(|t| > 4.5) with {df} degrees of freedom: {2 * tdist.sf(4.5, df):.2e}")

rng = np.random.default_rng(2026)
EXP, N, LOOK = 1000, 5000, 50            # experiments, calls per class, a look every 50
n = np.arange(LOOK, N + 1, LOOK)         # 100 looks
hits = np.zeros((2, 2))                  # rows: last look only, any look; columns: 1.96, 4.5
for _ in range(EXP // 100):              # 100 experiments at a time
    a, b = rng.normal(0, 20, (2, 100, N))          # no leak: both classes are the same
    m = [np.cumsum(x, 1)[:, n - 1] / n for x in (a, b)]
    v = [(np.cumsum(x * x, 1)[:, n - 1] - n * mx ** 2) / (n - 1) for x, mx in zip((a, b), m)]
    t = np.abs(m[0] - m[1]) / np.sqrt((v[0] + v[1]) / n)
    for j, c in enumerate((1.96, 4.5)):
        hits[0, j] += (t[:, -1] > c).sum()
        hits[1, j] += (t > c).any(axis=1).sum()
print(f"{EXP} experiments without a leak, {N} calls per class, {len(n)} looks:")
for i, name in enumerate(("last look only", "any of the looks")):
    print(f"  {name:16s}: |t| > 1.96 in {hits[i, 0] / EXP:.1%}, |t| > 4.5 in {hits[i, 1] / EXP:.1%}")
```

```text id="null-out" output-of="null_rate"
P(|t| > 1.96) for large samples: 5.00e-02
P(|t| > 4.5) for large samples: 6.80e-06
P(|t| > 10) for large samples: 1.52e-23
P(|t| > 4.5) with 5 degrees of freedom: 6.40e-03
P(|t| > 4.5) with 10 degrees of freedom: 1.14e-03
P(|t| > 4.5) with 30 degrees of freedom: 9.52e-05
1000 experiments without a leak, 5000 calls per class, 100 looks:
  last look only  : |t| > 1.96 in 4.9%, |t| > 4.5 in 0.0%
  any of the looks: |t| > 1.96 in 37.3%, |t| > 4.5 in 0.0%
```

</details>

Checked at the last look only, the 1.96 threshold raised a false alarm in 4.9% of the experiments, as it should. Checked at every one of the 100 looks, it raised one in 37.3%: a tester who stops as soon as $|t|$ passes 1.96 will condemn more than a third of constant-time functions. At 4.5 none of the 1000 experiments raised a false alarm, with one look or a hundred. The Student tail with 5 degrees of freedom, 0.0064, is about 940 times the normal value of $6.8 \times 10^{-6}$; with 30 degrees of freedom it has fallen to $9.5 \times 10^{-5}$.

The price of a strict threshold is power: a real but small leak needs more measurements to cross 4.5 than to cross 1.96. The section on [measurement counts](#samples) puts a number on that price.

<Quiz id="q2" />

## How dudect runs the test {#dudect}

Reparaz, Balasch and Verbauwhede presented dudect at DATE 2017 under the title "Dude, is my code constant time?". Their starting point was that the existing tools, such as Langley's ctgrind, which tracks secret data through the Valgrind instrumentation framework, and the ct-verif verifier of Almeida and others ([both described earlier](/constant-time-programming#tools)), all need some model of the hardware, and processor makers publish little about which instructions take data-dependent time. dudect instead measures the real program on the real processor and treats both as a black box. The prototype is about 300 lines of C, released into the public domain. Its method has three steps.

1. **Measure.** Time many calls of the function on inputs of the two classes, with the class of each call chosen at random and all inputs prepared before the timing starts. The clock is a [cycle counter](/timing-as-a-signal-and-cycle-counters#reading-time), such as the time-stamp counter on x86 or the SysTick timer on Arm microcontrollers; on smaller processors a high-resolution timer or external equipment can do the job.
2. **Post-process.** Optionally transform each measurement before the test. Two transformations are used: *cropping*, which discards measurements above a threshold, and *higher-order preprocessing*, which replaces each measurement by a function of it such as its squared distance from the class mean.
3. **Test.** Apply Welch's $t$-test to the two classes, updated one measurement at a time with Welford's method, or a non-parametric test such as Kolmogorov-Smirnov. A $|t|$ above 4.5 is taken as strong evidence that the distributions differ.

The released tool fixes the details, as Figure 3 shows. It uses the first batch of measurements only to set 100 cropping thresholds, at the percentiles $1 - 0.5^{10(i+1)/100}$ for $i$ from 0 to 99, that is from $1 - 0.5^{0.1} = 6.7\%$ up to $1 - 0.5^{10} = 99.90\%$, and then discards that batch. It runs 102 tests side by side: one on the raw times, one for each cropping threshold, and one second-order test that starts once a class has more than 10000 measurements. It gives no verdict before 10000 measurements, and a test enters the maximum only once its fixed class holds more than 10000 of them, so the cropped tests count from about 20000 measurements on. Above 500 the verdict is "definitely not constant time" and above 10 "probably not constant time". Below 10 it reports "for the moment, maybe constant time". The tool's threshold of 10 is more lenient than the 4.5 of the paper, which keeps false alarms from 102 tests and many looks well away.

![A flow of four boxes: measure a batch of calls with a random class for each call; set 100 crop thresholds from the first batch and drop it; update 102 Welch tests online, raw, 100 cropped and 1 second-order; report the largest |t| over the tests whose fixed class has more than 10000 calls. Three verdicts follow: above 500 definitely not constant time, above 10 probably not constant time, and at most 10 no evidence yet, with an arrow back to measuring more.](figures/dudect-flow.svg)

*Figure 3. The loop the released dudect tool runs.*

The core of the chapter's simulation of the method is shown below; it runs the 102 tests on the simulated timings of the compare.

```python id="dudect-core"
def percentiles(first_batch):
    q = 1 - 0.5 ** (10 * np.arange(1, 101) / 100)        # 100 levels from 0.067 to 0.999
    return np.quantile(first_batch, q)


def dudect(cls, t, n_first=1000):
    cuts = percentiles(t[:n_first])                      # one threshold set for both classes
    cls, t = cls[n_first:], t[n_first:]                  # the first batch only warms up
    tests = [np.ones(len(t), bool)] + [t < c for c in cuts]
    scores = []
    for keep in tests:
        a, b = t[keep & (cls == 0)], t[keep & (cls == 1)]
        if min(len(a), len(b)) >= 10:                    # skip a cut that leaves a class empty
            scores.append(abs(welch_t(a, b)))
    if len(t) > 20_000:                                  # second order: centred squares
        m = [t[cls == c].mean() for c in (0, 1)]
        y = (t - np.where(cls == 0, m[0], m[1])) ** 2
        scores.append(abs(welch_t(y[cls == 0], y[cls == 1])))
    return max(scores), abs(scores[0])
```

<details><summary>Full program</summary>

```python title="timing.py"
"""Simulated timings of a 16-byte compare, Welch's t and a dudect-style test (numpy only).

The model: a call costs BASE cycles plus PER_BYTE cycles for every byte compared, plus Gaussian noise with standard
deviation SD; in a fraction P_IRQ of calls an interrupt adds 2000 to 6000 cycles. Times are rounded to whole cycles.
The leaky compare stops at the first differing byte; the constant-time compare always reads all 16 bytes.
"""
import numpy as np

SECRET = np.arange(16, dtype=np.uint8)     # the stored tag: bytes 0, 1, 2, ..., 15
BASE, PER_BYTE, SD, P_IRQ = 100, 4, 20, 0.01


def bytes_compared(x):
    """Bytes an early-exit compare reads for each row of x (N x 16)."""
    differ = x != SECRET
    return np.where(differ.any(axis=1), differ.argmax(axis=1) + 1, 16)


def run_times(work, rng):
    noise = rng.normal(0, SD, work.shape)
    irq = rng.random(work.shape) < P_IRQ
    return np.rint(work + noise + irq * rng.uniform(2000, 6000, work.shape))


def measure(n, fixed, leaky, rng):
    """n calls; each call's class is a fresh random bit (0 = fixed input, 1 = random input)."""
    cls = rng.integers(0, 2, n)
    x = rng.integers(0, 256, (n, 16), dtype=np.uint8)
    x[cls == 0] = fixed
    nbytes = bytes_compared(x) if leaky else np.full(n, 16)
    return cls, run_times(BASE + PER_BYTE * nbytes, rng)


def welch_t(a, b):
    return (a.mean() - b.mean()) / np.sqrt(a.var(ddof=1) / len(a) + b.var(ddof=1) / len(b))


def percentiles(first_batch):
    q = 1 - 0.5 ** (10 * np.arange(1, 101) / 100)        # 100 levels from 0.067 to 0.999
    return np.quantile(first_batch, q)


def dudect(cls, t, n_first=1000):
    cuts = percentiles(t[:n_first])                      # one threshold set for both classes
    cls, t = cls[n_first:], t[n_first:]                  # the first batch only warms up
    tests = [np.ones(len(t), bool)] + [t < c for c in cuts]
    scores = []
    for keep in tests:
        a, b = t[keep & (cls == 0)], t[keep & (cls == 1)]
        if min(len(a), len(b)) >= 10:                    # skip a cut that leaves a class empty
            scores.append(abs(welch_t(a, b)))
    if len(t) > 20_000:                                  # second order: centred squares
        m = [t[cls == c].mean() for c in (0, 1)]
        y = (t - np.where(cls == 0, m[0], m[1])) ** 2
        scores.append(abs(welch_t(y[cls == 0], y[cls == 1])))
    return max(scores), abs(scores[0])
```

```python title="dudect_sim.py"
import numpy as np
from timing import SECRET, dudect, measure

rng = np.random.default_rng(2026)               # fixed seed: the same timings on every run
ZEROS = np.zeros(16, np.uint8)                  # the fixed class: 16 zero bytes
N, FIRST = 1_000_000, 1000
CHECK = (2000, 5000, 10_000, 20_000, 50_000, 100_000, 200_000, 500_000, 1_000_000)
runs = {"leaky": measure(N + FIRST, ZEROS, True, rng), "ct": measure(N + FIRST, ZEROS, False, rng)}
res = {k: [dudect(c[:n + FIRST], t[:n + FIRST], FIRST) for n in CHECK] for k, (c, t) in runs.items()}

c, t = runs["leaky"]
print("seed 2026; fixed class = 16 zero bytes, random class = random bytes")
print(f"leaky, all {N + FIRST:,} calls: means {t[c == 0].mean():.1f} and {t[c == 1].mean():.1f}, "
      f"medians {np.median(t[c == 0]):.0f} and {np.median(t[c == 1]):.0f} cycles")
print("        N   leaky raw |t|   leaky max |t|   ct max |t|")
for i, n in enumerate(CHECK):
    print(f"{n:9,d}  {res['leaky'][i][1]:12.2f}  {res['leaky'][i][0]:14.2f}  {res['ct'][i][0]:11.2f}")
cw, tw = measure(2000 + FIRST, SECRET, True, rng)          # white box: the fixed class is the secret
print(f"white box (fixed = secret), N = 2,000: max |t| = {dudect(cw, tw, FIRST)[0]:.1f}")
```

</details>

The simulation runs one million measurements after a first batch of 1000, black-box, with 16 zero bytes as the fixed input, for both the leaky and the constant-time compare. It prints the raw $|t|$ and the largest $|t|$ of the 102 tests at nine checkpoints. Unlike the released tool, the simulation counts every cropped test as soon as both classes have 10 calls, so its early rows show values the tool would not yet report.

```text id="dudect-out" output-of="dudect_sim"
seed 2026; fixed class = 16 zero bytes, random class = random bytes
leaky, all 1,001,000 calls: means 148.0 and 144.2, medians 108 and 104 cycles
        N   leaky raw |t|   leaky max |t|   ct max |t|
    2,000          0.46            3.98         2.15
    5,000          0.06            6.34         1.49
   10,000          0.17            9.64         1.61
   20,000          1.30           12.51         2.20
   50,000          0.30           21.00         1.45
  100,000          1.52           29.99         2.32
  200,000          1.98           42.38         0.95
  500,000          3.68           68.76         1.37
1,000,000          4.64           97.97         1.62
white box (fixed = secret), N = 2,000: max |t| = 66.6
```

The leaky compare crosses the paper's 4.5 between 2000 and 5000 measurements and the tool's 10 between 10000 and 20000, so the released tool would first say "probably not constant time" at about 20000 measurements. The constant-time compare never goes above 2.32. With the secret as the fixed input, 2000 measurements already give 66.6. The raw test, without cropping, needs the full million measurements to reach 4.64; the next section explains why.

The paper reports the same pattern on real code. A 16-byte compare built on `memcmp` ([not constant time](/constant-time-programming#compare)), tested white-box with the secret as the fixed input, failed within a few thousand measurements and reached $|t|$ of about 1000; tested black-box with a zero fixed input, it still failed but needed more measurements. A constant-time compare showed no leak up to 20 million measurements. The classic T-table AES code failed with a couple of thousand measurements, while a bitsliced AES showed no leak up to 4 million measurements (and none in an overnight run of almost a billion), and a vector-permute AES showed none in a billion. The most instructive case ran Curve25519 code on an ARM7TDMI microcontroller: the test found a leak within a few hundred measurements, caused by the core's multiplier, which finishes early when some operand bits are 0. The same source code had been verified as constant time for x86 with ct-verif.

<Quiz id="q3" />

## Cropping the slow tail {#cropping}

In the simulation the leaky compare's class means are 148.0 and 144.2 cycles, about 40 cycles above the medians of 108 and 104, because the 1% of interrupted calls add 4000 cycles on average. The interrupts keep the gap between the classes, but they inflate the noise. A call's time is the compare's cost plus Gaussian noise plus an interrupt term $X$ that is 0 with probability 0.99 and otherwise uniform on 2000 to 6000 cycles, a range with mean 4000 and variance $4000^2/12$, so

$$
\begin{aligned}
\operatorname{Var}(X) &= 0.01\,(4000^2 + 4000^2/12) - 40^2 \\
&= 173\,333 - 1600 = 171\,733,
\end{aligned}
$$

and the total standard deviation is $\sqrt{400 + 171\,733} = 414.9$ cycles instead of 20. Since $t$ grows like the gap divided by the noise, times $\sqrt{N}$, the raw test needs about $(414.9/20)^2 = 430$ times as many measurements as a test on the uninterrupted calls.

Timing distributions are skewed this way in general: an interrupt, a context switch or a cache miss caused by another program can delay a call but never speed it up. dudect therefore crops: it discards every measurement above a threshold and runs the test on the rest. Figure 4 shows the effect on the simulated compare. With cropping, the largest $|t|$ grows steadily with $\sqrt N$, reaching 97.97 at one million measurements; the raw test stays near the noise floor for most of the run.

![The largest absolute t against the number of measurements from 2000 to one million, both axes logarithmic, with dashed lines at 4.5 and 10. The leaky compare with cropping (red) rises in a straight line from about 4 to about 98. The leaky compare without cropping (orange, dashed) stays between 0.06 and 2 up to 200000 measurements and reaches 4.64 only at one million. The constant-time compare (grey) stays between about 1 and 2.3.](figures/tvsn.svg)

*Figure 4. Cropping turns a leak that the raw test barely sees at one million measurements into one it sees at a few thousand.*

Three rules keep cropping honest.

- **One threshold for both classes.** The cut is a percentile of the pooled measurements, so the classes are treated alike. Cropping each class at its own percentile could remove exactly the slow calls that carry the leak.
- **Many thresholds.** The best cut depends on the noise, which the tester does not know in advance, so dudect tries 100 of them. Keeping the fast part of the distribution tends to work well because the slow tail holds most of the noise that has nothing to do with the data.
- **A cropped test is a different test.** After cropping, the class means depend on the shape of each distribution as well as on its centre, so a cropped $t$-test also reacts to differences in spread. That makes it more sensitive, and it is still a fair test: under the null hypothesis both classes lose the same share of calls.

<Quiz id="q4" />

## Leaks in the spread: higher-order tests {#higher-order}

A difference in means is not the only way time can depend on data. Suppose the fixed input always takes 100 cycles, while a random input takes 92 or 108 cycles with equal probability, and every call has Gaussian noise with a standard deviation of 5 cycles. The class means are equal, so Welch's test on the raw times has nothing to find, but the spread differs: the random class has variance $25 + 64 = 89$ against 25 for the fixed class. A measured case of a difference in spread appears in the dudect paper: on the ARM7TDMI the fixed class of Curve25519 inputs had a visibly narrower timing distribution than the random class.

A **second-order test** catches it. Each measurement is replaced by its squared distance from its class mean, $y = (x - \bar x_{\text{class}})^2$, and Welch's test is run on the $y$ values. The mean of $y$ is the class's variance, so a first-order test on $y$ is a test of the variances. The same preprocessing, a centred product, is how higher-order power analysis attacks masked implementations, and dudect borrowed it from there. The simulation below runs both tests on 20000 calls of the example.

<details><summary>Full program</summary>

```python title="second_order.py"
import numpy as np
from timing import welch_t

rng = np.random.default_rng(2026)               # fixed seed
N = 20_000
cls = rng.integers(0, 2, N)                     # 0 = fixed input, 1 = random input
extra = np.where(cls == 0, 0, rng.choice([-8, 8], N))   # random inputs: 8 cycles faster or slower
t = np.rint(100 + extra + rng.normal(0, 5, N))
print(f"fixed: mean {t[cls == 0].mean():.2f}, sd {t[cls == 0].std(ddof=1):.2f}; "
      f"random: mean {t[cls == 1].mean():.2f}, sd {t[cls == 1].std(ddof=1):.2f}")
print("     N   first-order |t|   second-order |t|")
for n in (200, 1000, 5000, 20_000):
    c, x = cls[:n], t[:n]
    first = welch_t(x[c == 0], x[c == 1])
    y = (x - np.where(c == 0, x[c == 0].mean(), x[c == 1].mean())) ** 2   # centred squares
    second = welch_t(y[c == 0], y[c == 1])
    print(f"{n:6d}  {abs(first):15.2f}  {abs(second):17.2f}")
```

```text id="second-order-out" output-of="second_order"
fixed: mean 99.99, sd 4.98; random: mean 100.10, sd 9.41
     N   first-order |t|   second-order |t|
   200             0.88               6.79
  1000             0.38              14.92
  5000             1.15              33.03
 20000             1.04              68.04
```

</details>

The first-order $|t|$ never rises above 1.15, while the second-order $|t|$ is already 6.79 at 200 calls and 68.04 at 20000. The standard deviations, 4.98 and 9.41 cycles, match the model's $5$ and $\sqrt{89} = 9.43$.

A non-parametric test such as Kolmogorov-Smirnov compares the whole distributions at once and needs no choice of order, but it usually needs more measurements to reach a verdict. Leakage assessment of power traces uses the same higher-order idea at third and higher orders; [the TVLA chapter](/leakage-assessment-tvla) develops it.

> [!DEEPER] Going deeper
> Schneider and Moradi (CHES 2015) worked out higher-order $t$-tests in detail: at order $d$ each value is centred and raised to the power $d$, and from the third order on it is also standardised by the class's standard deviation. They also showed how to accumulate all the needed central moments in one pass, as Welford's method does for the variance, which is what makes higher-order tests on millions of measurements practical.

<Quiz id="q5" />

## How many measurements a leak needs {#samples}

Suppose the two classes differ by $\Delta$ cycles and both have noise with standard deviation $\sigma$. Write $d = \Delta/\sigma$ for the **effect size**. With $n$ measurements per class the standard error of the difference is $\sigma\sqrt{2/n}$, so

$$
\mathbb{E}[t] \approx \frac{\Delta}{\sigma\sqrt{2/n}} = d\sqrt{n/2} ,
$$

and $t$ scatters around that value with a standard deviation close to 1. The test detects the leak when $|t|$ exceeds the threshold $C$. Writing $z_{1-\beta}$ for the point a standard normal variable stays below with probability $1-\beta$, the leak is detected with probability $1-\beta$, the **power** of the test, when $d\sqrt{n/2} = C + z_{1-\beta}$, that is when

$$
n = 2\left(\frac{C + z_{1-\beta}}{d}\right)^{2} .
$$

The sample count grows with the square of the noise-to-signal ratio, as the number of repeated runs did in [the noise section](/timing-as-a-signal-and-cycle-counters#noise) of the timing chapter: halving the gap multiplies the measurements by four.

**Example.** A gap of 4 cycles under 20 cycles of noise has $d = 0.2$. Half of all tests detect it when $d\sqrt{n/2} = 4.5$, at $n = 2 \times (4.5/0.2)^2 = 1012.5$, so 1013 calls per class. For 95% power, with $z_{0.95} = 1.645$, it needs $n = 2 \times (6.145/0.2)^2 = 1888$ per class. The program checks this by running 2000 simulated tests at each of five sizes.

```python title="power.py"
import numpy as np
from scipy.stats import norm

rng = np.random.default_rng(2026)               # fixed seed
DELTA, SD, C, RUNS = 4.0, 20.0, 4.5, 2000       # gap and noise in cycles, threshold, experiments
d = DELTA / SD                                  # effect size


def n_for(power):                               # calls per class for a given detection rate
    return int(np.ceil(2 * ((C + norm.ppf(power)) / d) ** 2))


print(f"effect size d = {d}; n for 50%: {n_for(0.5)}, n for 95%: {n_for(0.95)}")
rows = []
for n in (250, 500, n_for(0.5), n_for(0.95), 4000):
    a = rng.normal(100, SD, (RUNS, n))
    b = rng.normal(100 + DELTA, SD, (RUNS, n))
    t = (b.mean(1) - a.mean(1)) / np.sqrt((a.var(1, ddof=1) + b.var(1, ddof=1)) / n)
    mu = d * np.sqrt(n / 2)                     # expected t
    pred = norm.sf(C - mu) + norm.cdf(-C - mu)
    rows.append((n, mu, pred, np.mean(np.abs(t) > C)))
    print(f"n = {n:4d}: expected t {mu:4.2f}, predicted {pred:6.1%}, "
          f"simulated {np.mean(np.abs(t) > C):6.1%}")
```

```text id="power-out" output-of="power"
effect size d = 0.2; n for 50%: 1013, n for 95%: 1888
n =  250: expected t 2.24, predicted   1.2%, simulated   1.3%
n =  500: expected t 3.16, predicted   9.0%, simulated   8.8%
n = 1013: expected t 4.50, predicted  50.0%, simulated  48.6%
n = 1888: expected t 6.14, predicted  95.0%, simulated  94.3%
n = 4000: expected t 8.94, predicted 100.0%, simulated 100.0%
```

![Percentage of 2000 simulated tests that detect a 4-cycle gap under 20 cycles of noise, against the measurements per class from 100 to 5000 on a log axis. A black curve, the prediction, rises from 0% near 100 through 50% near 1013 to 95% near 1888 and 100% by 4000. Five red simulated points lie on the curve at 250, 500, 1013, 1888 and 4000.](figures/power.svg)

*Figure 5. The detection rate of a fixed, real leak as the test grows.*

The simulated rates match the prediction within the sampling error of 2000 runs. At 500 calls per class this real leak is missed in more than 90% of tests, so a pass at that size carries little information.

dudect prints the same reasoning in its own units. It reports $\tau = t/\sqrt{N}$, where $N$ is the total number of measurements in the test, and $(5/\tau)^2$, the number of measurements at which the observed effect would reach $|t| = 5$. With equal classes $N = 2n$ and $\mathbb{E}[t] = d\sqrt{N}/2$, so $\tau \approx d/2$ and $(5/\tau)^2 \approx 100/d^2$. For $d = 0.2$ that is $\tau = 0.1$ and 2500 measurements in total.

<Quiz id="q6" />

## Measurement order and false failures {#order}

A test can also fail when nothing leaks, because the setup leaks instead. Take the constant-time compare, 164 cycles per call with 20 cycles of noise, on a machine that runs the first calls slower while caches fill and the clock settles: an extra 30 cycles at the start, decaying with a time constant of 2000 calls. The simulation times 20000 calls twice, once with all fixed calls first and all random calls second, and once with a random class for every call.

<details><summary>Full program</summary>

```python title="drift.py"
import numpy as np
from timing import welch_t

rng = np.random.default_rng(2026)               # fixed seed
N = 20_000
i = np.arange(N)
warm = 30 * np.exp(-i / 2000)                   # the first calls run slower while the machine warms up
t = np.rint(164 + warm + rng.normal(0, 20, N))  # constant time: the input never changes the cost
orders = {"blocked (all fixed, then all random)": (i >= N // 2).astype(int),
          "random class for every call": rng.integers(0, 2, N)}
for name, cls in orders.items():
    print(f"{name:37s}: |t| = {abs(welch_t(t[cls == 0], t[cls == 1])):6.2f}")
```

```text id="drift-out" output-of="drift"
blocked (all fixed, then all random) : |t| =  19.82
random class for every call          : |t| =   0.02
```

</details>

In the blocked order the fixed class absorbs almost all of the warm-up. Its mean is higher by about $30 \times 2000/10000 = 6$ cycles, the area under the warm-up curve spread over 10000 calls, against a standard error of $\sqrt{2 \times 400/10000} = 0.28$ cycles, and the test reports $|t| = 19.82$ for code that does not leak. With a random class for every call, the warm-up falls on both classes alike and $|t|$ is 0.02. Discarding the first batch, as dudect does, removes most of a short warm-up, but only random interleaving protects against slow drifts that last the whole run.

A genuine failure is also not the same as an exploitable leak. The dudect paper puts it plainly: leakage is necessary for a timing attack but not sufficient. A difference that shows up only after billions of measurements may be beyond reach if the application limits how often the operation can run. Treat a failure as a bug to understand and fix, and keep the size of the effect in view when judging the risk.

## What a pass means {#pass}

A passing test is a statement about one experiment: with these measurements, on this machine, for these input classes, the test found no evidence that time depends on the input. The authors of dudect stress that the output is statistical evidence and not a yes-or-no verdict: if a test fails to reject the null hypothesis with $N$ measurements, nothing follows about $N + 1$. Several limits follow from the earlier sections.

- **The test had finite power.** A pass rules out only leaks large enough to show up at the measured $N$. With one million measurements, half a million per class, the smallest effect detected with 95% power is $d = 6.145\sqrt{2/500\,000} = 0.0123$, about 0.25 cycles under 20 cycles of noise. A smaller leak can pass. Report $N$ and this bound with every pass, as power-analysis evaluations report a number of traces.
- **Only the inputs tried.** A leak that shows only for inputs that neither class contains, such as a guess that matches the first 15 bytes of a tag, is invisible to fixed-versus-random with the wrong fixed value. The choice of fixed inputs is part of the test.
- **Only this processor, compiler and build.** The Curve25519 code that passed a formal check for x86 leaked on the ARM7TDMI. A new compiler version, other optimisation settings, a different core or a microcode update can each change the result.
- **Only what the clock sees.** The test measures the function's own running time. A leak through the cache state left behind for another program, or through power consumption, need not change that time at all; [cache attacks](/cache-attack-classes) and power analysis need their own tests.
- **Only the statistics computed.** Welch's test sees differences in means, cropping adds some sensitivity to shape, and the second-order test sees differences in spread. Other differences need other tests.
- **Only the noise of this machine.** A noisy test machine lowers the power of every test, so a pass there is weaker than the same pass on a quiet one.

Static and formal tools, such as ctgrind-style tracking of secret data and ct-verif ([tools that check constant time](/constant-time-programming#tools)), check every path of the program but trust a model of the hardware. dudect checks the real hardware but only the inputs it sampled. Each covers a weakness of the other, and careful projects run both.

<Quiz id="q7" />

## A last exercise {#exercise}

A colleague tests a new constant-time compare with a dudect-style test. After 400000 measurements, about 200000 per class, the largest $|t|$ is 3.1. After cropping, the noise has a standard deviation of 30 cycles.

1. Does the function pass, and what exactly does the result show?
2. What is the smallest gap between the class means that this test would have detected with 95% power?
3. A rerun with four times as many measurements gives $|t| = 6.2$. What do you conclude, and what do you check first?

> [!SOLUTION] Show solution
> 1. The value 3.1 is below both 4.5 and 10, so the test finds no evidence of a leak at 400000 measurements. It does not show that the function runs in constant time: it shows only that any leak is too small to appear at this size, on this machine, for these classes.
> 2. With $n = 200\,000$ per class, 95% power needs $d\sqrt{n/2} = 4.5 + 1.645 = 6.145$, so
>
>    $$
>    d = 6.145\sqrt{2/200\,000} = 0.0194 .
>    $$
>
>    With $\sigma = 30$ cycles the smallest reliably detected gap is $0.0194 \times 30 = 0.58$ cycles.
> 3. Quadrupling the measurements doubles the expected $t$ of a real leak, and $6.2/3.1 = 2$ is exactly that growth, so the first result was most likely a real leak that was still below the threshold. Its size is $\tau = 3.1/\sqrt{400\,000} = 0.0049$, an effect size of about $2\tau = 0.0098$, or 0.29 cycles at $\sigma = 30$. Before blaming the code, check that each call's class was chosen at random and that no slow drift lines up with the classes; then look for the data-dependent instruction or branch in the compiled code.

## Sources {#sources}

- Reparaz, Balasch and Verbauwhede, "Dude, is my code constant time?", Design, Automation and Test in Europe (DATE), 2017, and the public dudect source code.
- Welch, "The generalization of 'Student's' problem when several different population variances are involved", Biometrika, 1947.
- Satterthwaite, "An approximate distribution of estimates of variance components", Biometrics Bulletin, 1946.
- Coron, Naccache and Kocher, "Statistics and secret leakage", Financial Cryptography, 2000.
- Goodwill, Jun, Jaffe and Rohatgi, "A testing methodology for side-channel resistance validation", NIST Non-Invasive Attack Testing Workshop, 2011.
- Schneider and Moradi, "Leakage assessment methodology: a clear roadmap for side-channel evaluations", CHES 2015.
