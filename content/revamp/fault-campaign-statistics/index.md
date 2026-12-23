---
title: "Fault Campaign Statistics: Binomial Rates, Wilson Intervals and How Many Injections"
slug: "fault-campaign-statistics"
date: "2026-12-23"
updated: "2026-12-23"
description: "Every rate a fault-injection campaign reports is a count divided by a number of trials. This chapter treats those rates as binomial estimates, shows where the usual interval fails, derives the Wilson interval and the number of injections a campaign needs, and compares two designs fairly."
tags: [hardware-security, fault-injection, fault-campaigns, statistics, confidence-intervals, wilson-interval, sample-size]
series: "hardware-security"
series_order: 133
teaches: [hws-campaign-design, hws-binomial-rate, hws-wilson-interval, hws-injection-sample-size]
mentions: [hws-fault-abstraction-ladder, hws-fault-model-parameters]
prerequisites: [fault-simulation-emulation-and-formal-analysis]
merged_from: []
---

A fault-injection campaign repeats one small experiment many times: inject a fault, let the design run, and record what happened. What it produces is a table of counts, and every rate it reports, such as "3.30% of the injections bypassed the check", is a count divided by a number of trials. When the injections are a sample of all possible faults, that rate is an estimate, and an estimate needs an error bar before anyone can act on it.

[The previous chapter](/fault-simulation-emulation-and-formal-analysis) described the levels at which faults are injected, from saboteurs in RTL simulation to FPGA emulation and formal analysis. Whatever the level, a campaign ends in counts, so the statistics in this chapter apply to all of them. The chapter answers three questions an evaluator faces: how precisely a campaign pins down a rate, how many injections a campaign needs, and when one design is really better than another. Every campaign here runs on a small Python model built in the chapter, so the true rates are known and each estimate can be checked against them.

**Prerequisites:** [fault models](/fault-models) for describing a fault by its location, timing, multiplicity and effect, and [the previous chapter](/fault-simulation-emulation-and-formal-analysis) for how campaigns are run.

## A campaign and its outcomes {#campaign}

A rate means something only when the reader knows which faults were tried and how each result was judged. A campaign therefore starts with decisions written down before the first injection, and Figure 1 shows them as a loop.

![Six numbered boxes from top to bottom: fault model, one bit flip in one cycle; fault list, census, random sample or guided; golden run, the run with no fault; inject one fault, run to the end or a timeout; compare and classify against the golden run; count and estimate, x of n with an interval. A blue arrow returns from compare and classify to inject one fault for the next fault. A red arrow returns from count and estimate to the fault list when the interval is too wide. Below, four outcome classes: masked, no visible effect; detected, an alarm or check fired; crash or hang, trap, lockup or timeout; corrupted, a wrong result such as a wrong allow.](figures/campaign-loop.svg)

*Figure 1. A campaign as a loop. Steps 4 and 5 run once per injection; step 6 can send the campaign back to choose more faults.*

1. **The fault model** says which faults are possible, as the tuple (location, timing, multiplicity, effect). In this chapter it is a single bit flip in one register that lasts for one access.
2. **The fault space** is every fault the model allows, and its size is written $N$. A campaign either runs all of them, which is a **census** (also called an exhaustive campaign), or a **random sample** of $n$ of them, or a **guided search** that spends its injections where earlier runs found sensitive spots. A guided search is good at finding vulnerable faults, but its hit rate says nothing about the space as a whole, because the faults were not chosen at random.
3. **The golden run** is the same workload with no fault. It is the reference against which every injected run is judged, so it must be deterministic.
4. **Each injection** runs the workload with one fault until it finishes or exceeds a time limit.
5. **The classifier** puts the result into exactly one outcome class.
6. **The estimate** turns the counts into rates with intervals, which is the subject of the rest of the chapter.

**Outcome classes.** Four classes cover most campaigns. A run is **masked** if everything observed equals the golden run. It is **detected** if a countermeasure (a parity check, a duplicated comparison, a glitch sensor) raised an alarm. It is a **crash or hang** if the design trapped, locked up or ran past the time limit. It is **corrupted** if it finished without an alarm but with a wrong result. For a security check the corrupted class splits by consequence: a **wrong allow** lets through an access that should have been refused, which is what an attacker wants, and a **wrong deny** refuses a legal access, which harms availability but leaks nothing. The rules must give every run exactly one class, so they need an order; here a fired alarm wins over everything else, because the alarm stops the access. [The lab chapter](/lab-fault-campaign-on-the-pmp-checker) applies these classes to a PMP check unit in RTL.

**A toy guard.** The running example is a guard that allows an access when $\mathrm{lo} \le \mathrm{addr} < \mathrm{hi}$. For each access it latches three 8-bit registers, lo = 0x40 (64), hi = 0xC0 (192) and the address. The golden run makes 100 accesses at addresses drawn once from a fixed seed; 57 of them fall inside the window. One fault flips one bit of one register during one access, so the fault space has

$$
N = 3 \times 8 \times 100 = 2400
$$

sites. A second version of the guard adds a parity bit to lo and to hi, so any single flip in them raises an alarm. The model classifies a site in a few lines:

```python title="toy.py"
"""A toy access guard: allow iff LO <= addr < HI, with three 8-bit registers."""
from collections import Counter
import numpy as np

LO, HI = 0x40, 0xC0                          # the allowed window is 64 to 191
ADDRS = [int(a) for a in np.random.default_rng(2026).integers(0, 256, 100)]
SITES = [(reg, bit, i) for reg in range(3) for bit in range(8) for i in range(100)]

def outcome(site, parity=False):
    """Flip one bit of lo, hi or addr (reg 0, 1, 2) during access i; classify it."""
    reg, bit, i = site
    regs = [LO, HI, ADDRS[i]]
    regs[reg] ^= 1 << bit
    if parity and reg < 2:
        return "detected"                    # parity guards lo and hi
    good = LO <= ADDRS[i] < HI
    got = regs[0] <= regs[2] < regs[1]
    if got == good:
        return "masked"
    return "wrong allow" if got else "wrong deny"

if __name__ == "__main__":
    for parity in (False, True):
        c = Counter(outcome(s, parity) for s in SITES)
        print("parity" if parity else "plain ", len(SITES), dict(sorted(c.items())))
```

```text id="toy-out" output-of="toy"
plain  2400 {'masked': 1994, 'wrong allow': 127, 'wrong deny': 279}
parity 2400 {'detected': 1600, 'masked': 600, 'wrong allow': 86, 'wrong deny': 114}
```

The census gives the exact rates for this fault model and workload. The plain guard lets 127 of the 2400 faults through as wrong allows, a rate of $127/2400 = 0.0529$. Figure 2 shows where they sit. Flips of address bits 6 and 7 change the decision on every access, because they move the address by 64 or 128 and the window is 128 wide; address bits 0 to 5 never matter, and only some flips of lo and hi do, on accesses near the edges of the window.

![A grid with 24 rows, one per register bit (the bits of lo, then hi, then addr, from top to bottom) and 100 columns, one per access. Most cells are grey (masked). In the lo and hi groups red and blue cells are scattered. The bottom two rows, address bits 6 and 7, are entirely red or blue: red at the accesses outside the window, blue at the accesses inside it. Legend: masked 1994, wrong allow 127, wrong deny 279.](figures/fault-space.svg)

*Figure 2. The 2400 fault sites of the plain guard, coloured by outcome.*

With parity, all $2 \times 8 \times 100 = 1600$ sites in lo and hi become detected. The wrong allows fall to 86, all of them from the address register, which the parity does not cover. The alarm also fires at the 1394 sites that were harmless in the plain guard; each of those turns a fault that would have done no harm into an alarm, which resets or halts the device, a cost the countermeasure adds.

The toy space is small enough for a census. A real processor is not: a core with 10,000 flip-flops observed over 100,000 cycles has $10^{9}$ single-flip sites, and even a fast simulator cannot run them all. A census also describes only its own fault model and workload; another workload, a longer window or two-bit faults give different rates.

<Quiz id="q1" />

## A rate is a binomial proportion {#binomial}

When the census is too large, the campaign draws $n$ sites at random and counts the $x$ that land in the class of interest, here wrong allows. The estimate of the rate is $\hat p = x/n$. To say how far $\hat p$ may be from the true rate $p$, we need a model of how $x$ varies from one campaign to the next.

Each injection is a trial with two results: the class of interest or anything else. If the trials are independent and each has the same probability $p$, the count $X$ follows the **binomial distribution**: for $x = 0, 1, \dots, n$,

$$
P(X = x) = \binom{n}{x} p^{x} (1-p)^{n-x}.
$$

Its mean is $np$ and its variance $np(1-p)$, so the estimate $\hat p = X/n$ has mean $p$ and **standard error**

$$
\mathrm{SE}(\hat p) = \sqrt{\frac{p(1-p)}{n}}.
$$

With $p = 0.05$ and $n = 200$ the standard error is $\sqrt{0.05 \times 0.95 / 200} = 0.0154$, so a campaign of 200 injections usually lands within about three points of the true rate. The standard error falls as $1/\sqrt{n}$: four times the injections halve it.

The program below runs one campaign of 200 random sites on the plain guard, then repeats the campaign 10,000 times to see how much $\hat p$ moves. It also prints two 95% intervals, the Wald and the Wilson interval, which the next two sections build; their code is the short module `intervals`, shown in [the Wilson section](#wilson). For now, read only the first two lines and the last three.

```python title="sample.py"
"""A random campaign of 200 injections on the plain guard, and its two intervals."""
import numpy as np
from intervals import wald, wilson
from toy import SITES, outcome

N, n = len(SITES), 200
census = sum(outcome(s) == "wrong allow" for s in SITES)
rng = np.random.default_rng(1)                       # seed of this campaign
picked = rng.choice(N, size=n, replace=False)        # 200 distinct sites
x = sum(outcome(SITES[j]) == "wrong allow" for j in picked)
print(f"census: {census}/{N} = {census / N:.4f}")
print(f"sample: x = {x} of n = {n}, p-hat = {x / n:.4f}")
print("Wald   [%.4f, %.4f]" % wald(x, n))
print("Wilson [%.4f, %.4f]" % wilson(x, n))

# The same campaign repeated 10,000 times with fresh sites: how much does p-hat move?
p = census / N
wa = np.array([outcome(s) == "wrong allow" for s in SITES])
phat = np.array([wa[rng.choice(N, size=n, replace=False)].mean() for _ in range(10000)])
print(f"spread of p-hat over 10000 campaigns: sd = {phat.std():.4f}")
print(f"binomial sqrt(p(1-p)/n) = {np.sqrt(p * (1 - p) / n):.4f}")
print(f"with finite-population factor = {np.sqrt(p * (1 - p) / n * (N - n) / (N - 1)):.4f}")
```

```text id="sample-out" output-of="sample"
census: 127/2400 = 0.0529
sample: x = 10 of n = 200, p-hat = 0.0500
Wald   [0.0198, 0.0802]
Wilson [0.0274, 0.0896]
spread of p-hat over 10000 campaigns: sd = 0.0152
binomial sqrt(p(1-p)/n) = 0.0158
with finite-population factor = 0.0152
```

This campaign found 10 wrong allows, an estimate of 0.0500 against the true 0.0529. Over 10,000 repeats the estimates spread with a standard deviation of 0.0152, slightly less than the binomial 0.0158. The difference comes from drawing distinct sites from a finite space. Sampling without replacement multiplies the standard error by the **finite-population factor** $\sqrt{(N-n)/(N-1)}$, which is $\sqrt{2200/2399} = 0.958$ here and brings the prediction to 0.0152. When $n$ is a small fraction of $N$ the factor is close to 1 and the plain binomial model is accurate.

The model rests on assumptions that a campaign must earn.

- **Random selection from the space being described.** A uniform random sample of sites gives every trial the same $p$, the fraction of sites in the class. A grid sweep or a guided search is not a random sample: its count is a census of the points it visited and says nothing about the rest of the space.
- **Independent trials.** In simulation each run restarts from the same state, so trials are independent. On a physical bench, drift in temperature or trigger timing can make neighbouring injections alike.
- **One outcome per site.** In simulation the same fault always gives the same outcome. With physical injection the same glitch parameters can give different outcomes on different attempts, so $p$ describes the setup as well as the design; [the section on reproducibility](#reproducible) shows how to measure this.

<Quiz id="q2" />

## The Wald interval and where it fails {#wald}

A **95% confidence interval** is a range computed from the data by a rule that, over many repeated campaigns, contains the true $p$ in 95% of them. The fraction of campaigns whose interval contains $p$ is the rule's **coverage**, and a good rule has coverage close to its nominal 95% for every $p$.

The interval most textbooks give first is the **Wald interval**, which plugs the estimate into the standard error:

$$
\hat p \pm z \sqrt{\frac{\hat p(1-\hat p)}{n}}, \qquad z = 1.96,
$$

where $z$ is the point below which 97.5% of a standard normal distribution lies, leaving 2.5% in each tail. For the campaign above, $\sqrt{0.05 \times 0.95/200} = 0.0154$ and $1.96 \times 0.0154 = 0.0302$, so the interval is $[0.0198, 0.0802]$, which contains the true 0.0529.

The trouble starts at small counts, which is where fault campaigns live. Take a pilot campaign of 50 injections on the parity guard, whose true wrong-allow rate is $86/2400 = 0.0358$.

- If it sees $x = 0$, then $\hat p = 0$, the square root is 0, and the interval is $[0, 0]$. It claims the rate is exactly zero, a certainty that 50 trials cannot give.
- If it sees $x = 1$, then $\hat p = 0.02$, $1.96\sqrt{0.02 \times 0.98/50} = 0.0388$, and the interval is $[-0.0188, 0.0588]$, with a lower limit no rate can have.

![For counts x from 0 to 5 out of 50, two horizontal bars each: grey for the Wald interval and red for the Wilson interval, with a black dot at x/50. The Wald interval for x = 0 is a single point at zero; the Wald intervals for x = 1, 2 and 3 cross below zero. Every Wilson interval starts at or above zero and reaches further to the right; for x = 0 it runs from 0 to about 0.07.](figures/wald-wilson.svg)

*Figure 3. Wald and Wilson 95% intervals for small counts out of 50 injections.*

The NIST/SEMATECH e-Handbook of Statistical Methods calls the Wald form inferior for exactly this reason, and it gives one criterion for when the normal approximation behind it is reasonable: at least 5 expected outcomes of each kind, $\min\{np, n(1-p)\} \ge 5$. A campaign of 50 injections at $p = 0.0358$ expects fewer than 2.

Coverage can be computed exactly. For a given $p$, add $P(X = x)$ over every count $x$ whose interval contains $p$. The program does that at $n = 50$ for three intervals (the Wilson and exact intervals are the subject of the next section), then checks the result by resampling: it runs 10,000 pilot campaigns of 50 sites on the parity guard.

<details><summary>Full program</summary>

```python title="coverage.py"
"""How often does a nominal 95 % interval contain the true rate? Exact sums, then a resampling check."""
from math import comb
import numpy as np
from intervals import exact, wald, wilson
from toy import SITES, outcome


def coverage(method, n, p):
    """Sum P(X = x) over every count x whose interval contains p."""
    return sum(comb(n, x) * p**x * (1 - p)**(n - x)
               for x in range(n + 1) if method(x, n)[0] <= p <= method(x, n)[1])


n = 50
for p in (0.01, 0.02, 0.05, 0.1, 0.3, 0.5):
    w, s, e = (coverage(m, n, p) for m in (wald, wilson, exact))
    print(f"n = {n}, p = {p}: Wald {w:.3f}  Wilson {s:.3f}  exact {e:.3f}")

wa = np.array([outcome(s, parity=True) == "wrong allow" for s in SITES])
rng = np.random.default_rng(2)                       # 10,000 campaigns of 50 distinct sites
xs = [int(wa[rng.choice(len(SITES), size=n, replace=False)].sum()) for _ in range(10000)]
print(f"parity guard, p = {wa.mean():.4f}; campaigns with x = 0: {xs.count(0)}")
for name, m in (("Wald", wald), ("Wilson", wilson)):
    hits = sum(m(x, n)[0] <= wa.mean() <= m(x, n)[1] for x in xs)
    print(f"{name} covers the true p in {hits} of 10000 campaigns")
```

</details>

```text id="coverage-out" output-of="coverage"
n = 50, p = 0.01: Wald 0.395  Wilson 0.911  exact 0.986
n = 50, p = 0.02: Wald 0.635  Wilson 0.922  exact 0.982
n = 50, p = 0.05: Wald 0.920  Wilson 0.962  exact 0.988
n = 50, p = 0.1: Wald 0.879  Wilson 0.970  exact 0.970
n = 50, p = 0.3: Wald 0.935  Wilson 0.957  exact 0.969
n = 50, p = 0.5: Wald 0.935  Wilson 0.935  exact 0.967
parity guard, p = 0.0358; campaigns with x = 0: 1560
Wald covers the true p in 8426 of 10000 campaigns
Wilson covers the true p in 9687 of 10000 campaigns
```

At $p = 0.01$ the "95%" Wald interval contains the true rate only 39.5% of the time, because most campaigns of 50 see no event at all and report $[0, 0]$. On the toy, 1560 of the 10,000 pilot campaigns saw no wrong allow, and the Wald interval missed the true rate in 1574 campaigns in all, about one in six. Figure 4 plots the exact coverage for every $p$ from 0.005 to 0.5. The Wald curve falls to 0.222 at the left edge and saw-tooths below 0.95 even at moderate $p$, because the count is discrete and the set of counts whose interval contains $p$ changes in jumps. Brown, Cai and DasGupta (Statistical Science, 2001) studied this behaviour in detail and called the coverage of the Wald interval chaotic; they recommend the Wilson interval for small samples.

![Coverage against the true rate p from 0.005 to 0.5 on a log axis, for n = 50, with a dashed line at 0.95. The grey Wald curve starts near 0.22 at p = 0.005 and rises in a jagged line that still dips well below 0.95 at moderate p. The red Wilson curve stays close to 0.95 with small saw-teeth. The blue exact curve stays above 0.95 everywhere.](figures/coverage.svg)

*Figure 4. Exact coverage of three nominal 95% intervals at $n = 50$.*

<Quiz id="q3" />

## The Wilson interval {#wilson}

The Wald interval has two estimates in it: $\hat p$ for the centre and $\hat p$ again inside the standard error. When $\hat p$ is 0, the second use says the rate cannot vary, and the interval collapses. Wilson's idea, published in 1927 (Journal of the American Statistical Association), is to ask the question the other way round: which values of $p$ would make the observed $\hat p$ unsurprising? For a candidate $p$ the standard error is $\sqrt{p(1-p)/n}$, computed from the candidate itself, and $p$ is kept if

$$
\frac{|\hat p - p|}{\sqrt{p(1-p)/n}} \le z.
$$

The interval is the set of all candidates that pass. Squaring both sides gives a quadratic inequality in $p$,

$$
\begin{aligned}
(\hat p - p)^2 &\le \frac{z^2}{n}\, p(1-p),\\
0 &\ge \Big(1 + \frac{z^2}{n}\Big) p^2\\
&\quad - \Big(2\hat p + \frac{z^2}{n}\Big) p + \hat p^2,
\end{aligned}
$$

and the limits are the two roots:

$$
p = \frac{\hat p + \dfrac{z^2}{2n} \pm z \sqrt{\dfrac{\hat p(1-\hat p)}{n} + \dfrac{z^2}{4n^2}}}{1 + \dfrac{z^2}{n}}.
$$

> [!THEOREM] The Wilson score interval
> For $x$ events in $n$ independent trials, $\hat p = x/n$ and $z = 1.96$ for 95%, the limits above form the Wilson interval. It always lies inside $[0, 1]$, its width is never zero, and its centre $(\hat p + z^2/2n)/(1 + z^2/n)$ is pulled from $\hat p$ toward $1/2$.

The pull toward $1/2$ works roughly as if the campaign had seen $z^2/2 \approx 1.92$ extra events and as many extra non-events. That small correction is what keeps the interval honest at small counts.

**Zero events.** With $x = 0$ the formula simplifies to $[0,\; z^2/(n + z^2)]$. For the pilot of 50 that is $3.84/53.84 = 0.0713$: no wrong allow in 50 injections is consistent with a true rate of up to about 7%.

**One event.** With $x = 1$ out of 50 the interval is $[0.0035, 0.1050]$, which starts above zero because one event has been seen.

**Ten events in 200.** For the campaign of the previous section, step by step:

1. $z^2 = 3.8415$, so $z^2/n = 0.0192$ and the denominator is $1.0192$.
2. The centre is $(0.05 + 0.0096)/1.0192 = 0.0585$.
3. The half-width is $1.96\sqrt{0.0002375 + 0.000024}/1.0192 = 0.0311$.
4. The interval is $[0.0274, 0.0896]$, the program's value, and it contains the true 0.0529.

The functions the programs share are short:

```python id="intervals-core"
Z95 = NormalDist().inv_cdf(0.975)            # 1.959964..., two-sided 95 %


def wald(x, n, z=Z95):
    p = x / n
    h = z * sqrt(p * (1 - p) / n)
    return p - h, p + h


def wilson(x, n, z=Z95):
    p, z2 = x / n, z * z
    centre = (p + z2 / (2 * n)) / (1 + z2 / n)
    half = z * sqrt(p * (1 - p) / n + z2 / (4 * n * n)) / (1 + z2 / n)
    return centre - half, centre + half
```

<details><summary>Full program</summary>

```python title="intervals.py" id="intervals-full"
"""Binomial confidence intervals: Wald, Wilson and exact (Clopper-Pearson)."""
from math import exp, lgamma, log, sqrt
from statistics import NormalDist

Z95 = NormalDist().inv_cdf(0.975)            # 1.959964..., two-sided 95 %


def wald(x, n, z=Z95):
    p = x / n
    h = z * sqrt(p * (1 - p) / n)
    return p - h, p + h


def wilson(x, n, z=Z95):
    p, z2 = x / n, z * z
    centre = (p + z2 / (2 * n)) / (1 + z2 / n)
    half = z * sqrt(p * (1 - p) / n + z2 / (4 * n * n)) / (1 + z2 / n)
    return centre - half, centre + half


def cdf(x, n, p):
    """P(X <= x) for X ~ Binomial(n, p), summed in log space."""
    if x < 0:
        return 0.0
    if p <= 0 or x >= n:
        return 1.0
    if p >= 1:
        return 0.0
    lc = lambda k: lgamma(n + 1) - lgamma(k + 1) - lgamma(n - k + 1)
    return min(1.0, sum(exp(lc(k) + k * log(p) + (n - k) * log(1 - p)) for k in range(x + 1)))


def solve(f, target):
    """The p in (0, 1) where the decreasing function f(p) equals target (bisection)."""
    lo, hi = 0.0, 1.0
    for _ in range(100):
        mid = (lo + hi) / 2
        lo, hi = (mid, hi) if f(mid) > target else (lo, mid)
    return (lo + hi) / 2


def exact(x, n, alpha=0.05):
    lower = 0.0 if x == 0 else solve(lambda p: cdf(x - 1, n, p), 1 - alpha / 2)
    upper = 1.0 if x == n else solve(lambda p: cdf(x, n, p), alpha / 2)
    return lower, upper
```

</details>

Figure 4 shows what the correction buys. Over $p$ from 0.005 to 0.5 at $n = 50$, Wilson's coverage stays between 0.895 and about 0.98, and on the toy it contained the true rate in 9687 of 10,000 pilot campaigns. It is not exactly 95% everywhere, because no interval for a discrete count can be, but it never collapses.

**Reading a published rate.** In 2026, Larmann and colleagues (DATE) evaluated their PMP snapshot engine, which reloads a stored PMP configuration in one cycle and guards it with parity, by injecting random faults in RTL simulation, 100,000 runs per scenario (the design is described in [the PMP reconfiguration chapter](/pmp-in-practice-reconfiguration-and-limits#snapshot-engine)). Without the engine, an attack that corrupts the PMP registers succeeded in 3.30% of the runs; with it, in 0.00%.

- The first rate is about 3300 events in 100,000. At this count every interval agrees: Wilson gives $[3.19\%, 3.41\%]$, and so does Wald.
- If the second count was zero, the Wilson upper limit is $3.84/100{,}004 = 0.0038\%$. The honest reading is "below about 4 in 100,000 at 95% confidence, for random faults of this model", which is a strong result but a weaker statement than "never".
- A rate printed as 0.00% with two decimals allows any count from 0 to 4 out of 100,000. With 4 events the exact upper limit is 0.010%, nearly three times higher. A campaign report should give the count and $n$, and the percentage only as a convenience.

> [!DEEPER] Going deeper
> **The exact interval.** Clopper and Pearson (Biometrika, 1934) built the interval directly from binomial tail sums, with no normal approximation. The upper limit $p_U$ is the rate at which seeing $x$ or fewer events has probability $\alpha/2$, and the lower limit $p_L$ the rate at which seeing $x$ or more has probability $\alpha/2$:
>
> $$
> \begin{aligned}
> \sum_{k=0}^{x} \binom{n}{k} p_U^k (1-p_U)^{n-k} &= \frac{\alpha}{2},\\
> \sum_{k=x}^{n} \binom{n}{k} p_L^k (1-p_L)^{n-k} &= \frac{\alpha}{2}.
> \end{aligned}
> $$
>
> The function `exact` solves both by bisection. Its coverage is at least 95% for every $p$ (the blue curve in Figure 4 never drops below 0.95), at the price of being wider than needed; the NIST handbook recommends it for small counts.
>
> **The rule of three.** With $x = 0$ the upper equation has one term, $(1-p_U)^n = \alpha/2$, so $p_U = 1 - (\alpha/2)^{1/n}$. For 100,000 runs that is 0.0037%. A one-sided 95% bound uses $\alpha$ instead of $\alpha/2$: $p_U = 1 - 0.05^{1/n} \approx -\ln(0.05)/n \approx 3/n$, which is 0.0030% for 100,000 runs. This "rule of three" is a handy check: zero events in $n$ trials bounds the rate at about $3/n$.

<Quiz id="q4" />

## How many injections? {#sample-size}

Before a campaign, the evaluator usually knows the precision needed: a wrong-allow rate to within one percentage point, say. The question is how many injections buy that precision.

**The margin formula.** Call the desired half-width of the interval the **margin** $\delta$. Setting the normal half-width equal to it and solving for $n$ gives

$$
z\sqrt{\frac{p(1-p)}{n}} = \delta
\quad\Longrightarrow\quad
n = \frac{z^2\, p(1-p)}{\delta^2}.
$$

The rate $p$ is unknown before the campaign, but $p(1-p)$ is at most $1/4$, reached at $p = 0.5$, so $p = 0.5$ gives a size that is enough whatever the rate turns out to be. For a margin of one point at 95%,

$$
n = \frac{1.96^2 \times 0.25}{0.01^2} = 9604.
$$

Precision is expensive: the size grows as $1/\delta^2$, so halving the margin quadruples the campaign. If an earlier campaign showed that $p$ is near 0.05, the factor $p(1-p)$ shrinks and fewer injections suffice.

**Leveugle's formula for a finite fault space.** Leveugle, Calvez, Maistri and Vanhauwaert (DATE 2009) pointed out that fault-injection studies often drew a random subset of faults without stating the error or confidence that subset gives, and borrowed the sample-size formula that opinion surveys use. A campaign draws distinct sites from a space of $N$, so the standard error carries the finite-population factor from [the binomial section](#binomial). With margin $e$ and the normal quantile written $t$, as in the paper, solving $e = t\sqrt{p(1-p)/n}\,\sqrt{(N-n)/(N-1)}$ for $n$ gives

$$
n = \frac{N}{1 + e^2\,\dfrac{N-1}{t^2\, p(1-p)}}.
$$

Write $A$ for the term $e^2 (N-1)/(t^2 p(1-p))$. For the toy space, $N = 2400$, $e = 0.01$, $t = 1.96$ and $p = 0.5$, and rounding $n$ up:

$$
\begin{aligned}
A &= \frac{0.0001 \times 2399}{0.9604} = 0.2498,\\
n &= \frac{N}{1 + A} = \frac{2400}{1.2498} = 1921.
\end{aligned}
$$

That is 80% of the space, and the census costs only 479 more runs, so for a space this small the census is the better choice. As $N$ grows the formula approaches the margin formula's 9604, which is why a campaign on a core with $10^{9}$ sites needs about the same number of injections as one on a space of a million.

A short program computes every size in this section: the margin formula for four margins, Leveugle's formula for three fault spaces and the zero-event sizes used below. Figure 5 plots the first two.

<details><summary>Full program</summary>

```python title="sample_size.py"
"""How many injections? The margin formula, Leveugle's finite fault space, zero-failure runs."""
from math import ceil, log
from intervals import Z95


def n_margin(delta, p=0.5, z=Z95):
    return ceil(z * z * p * (1 - p) / delta**2)


def n_leveugle(N, e, p=0.5, t=Z95):
    return ceil(N / (1 + e * e * (N - 1) / (t * t * p * (1 - p))))


def n_zero(p0, conf=0.95):
    return ceil(log(1 - conf) / log(1 - p0))


if __name__ == "__main__":
    for d in (0.05, 0.02, 0.01, 0.005):
        print(f"margin {d}: n = {n_margin(d)} at p = 0.5, {n_margin(d, p=0.05)} at p = 0.05")
    for N in (2400, 100_000, 10**9):
        print(f"fault space N = {N}: n = {n_leveugle(N, 0.01)} for margin 0.01")
    for p0 in (0.01, 0.001):
        print(f"0 failures in {n_zero(p0)} runs: p < {p0} at 95 % confidence")
```

```text id="sample-size-out" output-of="sample_size"
margin 0.05: n = 385 at p = 0.5, 73 at p = 0.05
margin 0.02: n = 2401 at p = 0.5, 457 at p = 0.05
margin 0.01: n = 9604 at p = 0.5, 1825 at p = 0.05
margin 0.005: n = 38415 at p = 0.5, 7299 at p = 0.05
fault space N = 2400: n = 1921 for margin 0.01
fault space N = 100000: n = 8763 for margin 0.01
fault space N = 1000000000: n = 9604 for margin 0.01
0 failures in 299 runs: p < 0.01 at 95 % confidence
0 failures in 2995 runs: p < 0.001 at 95 % confidence
```

</details>

![Number of injections against the margin, both on log axes, for p = 0.5. The black line for an unlimited fault space falls as one over the margin squared, from about 38,000 at a margin of 0.005 to about 100 at 0.1. The dashed blue line for a space of 100,000 sites runs just below it at small margins. The red line for a space of 2,400 sites levels off below 2,400 as the margin shrinks.](figures/sample-size.svg)

*Figure 5. Injections needed for a 95% margin, for an unlimited fault space and two finite ones.*

**Planning for zero events.** For a countermeasure, the expected count of wrong allows is often zero, and the goal is a bound: "the rate is below $p_0$". If the true rate were $p_0$, the chance of seeing no event in $n$ runs is $(1-p_0)^n$; making that at most 5% needs

$$
n \ge \frac{\ln 0.05}{\ln(1-p_0)} \approx \frac{3}{p_0},
$$

which is 299 runs for $p_0 = 0.01$ and 2995 for $p_0 = 0.001$. If even one event appears, the bound no longer holds and the campaign has found something to look at.

**Costs and limits.** At an assumed one second per injection on a physical bench, the 9604-injection campaign takes about 2.7 hours, and a margin of half a point takes about 10.7 hours. Two cautions apply. The margin formula comes from the normal approximation, so for small expected rates it is better to check the planned $n$ with the Wilson width or to plan for a bound as above. And a random sample estimates how common a class is; it does not find every member. If 2 sites out of $10^{9}$ open the device, a campaign of 9604 random injections meets either of them with probability about $2 \times 10^{-5}$, so finding rare, specific weaknesses calls for a census of a well-chosen window, a guided search or formal analysis.

<Quiz id="q5" />

## Comparing two designs {#compare}

The usual reason for a campaign is a comparison: does the countermeasure lower the wrong-allow rate, and by more than chance could explain?

**Two independent campaigns.** If design 1 shows $x_1$ events in $n_1$ injections and design 2 shows $x_2$ in $n_2$, the standard test (NIST handbook, comparing two proportions) pools the two samples under the hypothesis that the rates are equal and computes

$$
\begin{aligned}
z &= \frac{\hat p_1 - \hat p_2}{\mathrm{SE}}, \qquad \hat p = \frac{x_1 + x_2}{n_1 + n_2},\\
\mathrm{SE} &= \sqrt{\hat p\,(1-\hat p)\Big(\frac{1}{n_1} + \frac{1}{n_2}\Big)}.
\end{aligned}
$$

Like [Welch's $t$](/testing-for-timing-leaks-welch-and-dudect#welch) in timing-leak testing, $z$ is a difference divided by its standard error. A value of $|z|$ above 1.96 says the difference is unlikely to be chance at the 5% level. For small counts the handbook points to Fisher's exact test, which uses the counts directly.

**The same sites on both designs.** In simulation there is a better option: inject the same sampled faults into both designs. The program draws 600 sites, runs each on both guards and records the pair of outcomes.

```python title="compare.py"
"""Plain against parity on the same 600 sampled sites: unpaired and paired tests."""
from collections import Counter
from math import sqrt
import numpy as np
from toy import SITES, outcome

n = 600
picked = np.random.default_rng(3).choice(len(SITES), size=n, replace=False)
pairs = [(outcome(SITES[j]), outcome(SITES[j], parity=True)) for j in picked]
x1 = sum(a == "wrong allow" for a, _ in pairs)
x2 = sum(b == "wrong allow" for _, b in pairs)
pool = (x1 + x2) / (2 * n)
z = (x1 - x2) / n / sqrt(pool * (1 - pool) * 2 / n)
print(f"plain {x1}/{n}, parity {x2}/{n}, unpaired z = {z:.2f}")

wa = [(a == "wrong allow", d == "wrong allow") for a, d in pairs]
b = sum(u and not v for u, v in wa)                  # wrong allow only in plain
c = sum(v and not u for u, v in wa)                  # wrong allow only with parity
print(f"discordant sites: plain-only {b}, parity-only {c}, paired z = {(b - c) / sqrt(b + c):.2f}")
for (a, d), k in sorted(Counter(pairs).items()):
    print(f"  {a:>11} -> {d:<11} {k}")
```

```text id="compare-out" output-of="compare"
plain 34/600, parity 24/600, unpaired z = 1.35
discordant sites: plain-only 10, parity-only 0, paired z = 3.16
       masked -> detected    360
       masked -> masked      142
  wrong allow -> detected    10
  wrong allow -> wrong allow 24
   wrong deny -> detected    41
   wrong deny -> wrong deny  23
```

Treated as two independent samples, 34 against 24 wrong allows out of 600 gives $z = 1.35$, and the test cannot tell the designs apart. The pairing changes the picture. At 24 sites both designs fail and at most sites both pass; those sites say nothing about the difference. Only the **discordant** sites, where the designs disagree, carry information: 10 sites are wrong allows only in the plain guard, and none only in the parity guard. McNemar's test (Psychometrika, 1947) compares the two discordant counts $b$ and $c$:

$$
z = \frac{b - c}{\sqrt{b + c}} = \frac{10 - 0}{\sqrt{10}} = 3.16.
$$

With so few discordant sites the exact version is better: if the designs were equally good, each of the 10 would go either way with probability one half, and all 10 going the same way, in either direction, has probability $2 \times 0.5^{10} = 0.002$. The paired campaign detects the improvement that the unpaired analysis of the same 600 runs misses, because pairing removes the variation between sites.

The outcome table shows the other half of a fair comparison. The 10 wrong allows the parity removed became detections, and so did 41 wrong denies and 360 masked sites. Those 360 alarms are faults that would have done no harm; in a deployed device each one resets or halts the system. A comparison should report every class for both designs, because a countermeasure can lower one class by moving faults into another (more crashes, more alarms), and a lower wrong-allow count alone overstates its benefit.

Two more cautions. Two 95% intervals that overlap do not show that the designs are equal; here the Wilson intervals for 34/600 and 24/600 overlap, yet the paired test finds the difference. And a hardened design has a different fault space: the two parity bits are flip-flops that can be hit too (the toy leaves them out), and added logic can change the timing that clock or voltage glitches exploit. Rates should be stated per injection over a fault space that is described for each design.

> [!DEEPER] Going deeper
> **How many injections a comparison needs.** To detect a difference between rates $p_1$ and $p_2$ with two independent campaigns, at the 5% level and with an 80% chance of success (the **power**, as in [timing-leak tests](/testing-for-timing-leaks-welch-and-dudect#samples)), each campaign needs about
>
> $$
> \begin{aligned}
> n &\approx \frac{(z_{0.975} + z_{0.8})^2\, V}{(p_1 - p_2)^2},\\
> V &= p_1(1-p_1) + p_2(1-p_2)
> \end{aligned}
> $$
>
> injections, with $z_{0.975} = 1.96$ and $z_{0.8} = 0.84$. For the toy's true rates 0.0529 and 0.0358 that is about 2300 per design, nearly the whole space of 2400. A paired campaign needs far fewer, which is why simulation campaigns that can replay a fault list should compare designs on the same list.

<Quiz id="q6" />

## Making a campaign reproducible {#reproducible}

A rate is only as good as the ability of someone else, or yourself a month later, to get it again. Reproducibility comes from recording everything that decides an outcome.

- **One row per injection.** Store the fault (register, bit, cycle, or the glitch parameters), the seed, the observed values and the class. Every count in a report can then be recomputed, and any single run replayed.
- **Every seed fixed and printed.** The programs in this chapter seed each generator, so running one twice gives identical output. A sample drawn from an unrecorded seed cannot be redrawn.
- **A deterministic golden run.** In RTL simulation, registers without a reset start at a simulator-chosen value. Verilator can randomise them (build with `--x-initial unique`, run with `+verilator+rand+reset+2`) under a seed set with `+verilator+seed+<value>`; whatever setting is used, it belongs in the log, because a different initial state is a different experiment.
- **A pinned design and workload.** The fault space is defined by the netlist or RTL version and the program it runs; a report names both.

**Repeatability on a bench.** With physical injection, the same glitch parameters do not always give the same effect, because of trigger jitter, temperature and supply noise. A useful measure is the **reproducibility ratio**: repeat one parameter set $n$ times and report the fraction of attempts that give the same effect, with its interval. If 90 of 100 repeats agree, the Wilson interval is $[0.826, 0.945]$ (Wald would give $[0.841, 0.959]$). A single result of 90 out of 100 cannot say whether the true ratio is 0.85 or 0.93, because both lie inside that interval. A rule that keeps parameter sets with at least 90 of 100 agreeing still keeps a set whose true ratio is 0.85 about one time in ten.

**What a campaign report states.** The fault model; the fault space and its size $N$; how faults were selected, with the seed; $n$; the count in every outcome class for every design; the interval method and confidence level. With these, a reader can recompute every rate and every interval in the report. Shares inside a class need their own denominator: a statement such as "100% of the corruptions hit bit 0" may rest on 2 corrupted runs, and 2 of 2 has an exact 95% interval from 0.158 to 1.

<Quiz id="q7" />

## Where the rates stop applying {#limits}

Every number in this chapter is a rate for random faults drawn from a stated model. An attacker does not draw faults at random. On the parity guard, random single flips give wrong allows at 86 of 2400 sites, a rate of 0.0358, but an attacker who can aim a fault at address bit 7 succeeds on every access outside the window. The snapshot engine stores each configuration as a grid of bits with a parity bit for every row and every column; that detects every random single flip, yet four flips placed on the corners of a rectangle leave every row and column parity unchanged and pass unseen. Evaluators of aimed attacks therefore also count attempts: if each attempt succeeds independently with probability $p$, the number of attempts up to the first success is geometric with mean $1/p$, about 28 for the parity guard's rate, and a glitch sensor that sees every attempt has that many chances to react. A low or zero rate from a random campaign measures robustness against unaimed faults; resistance to an aimed attacker needs a census of the sensitive window, a guided search or a formal argument, which is why [the countermeasure chapters](/fault-countermeasures-in-hardware) are evaluated both ways.

**A last exercise.** A design has a fault space of $N = 20{,}000$ single-flip sites. You want the wrong-allow rate to within two percentage points at 95% confidence and know nothing about it in advance. How many random injections do you need? If the campaign then finds no wrong allow, what is the Wilson upper limit?

> [!SOLUTION] Show solution
>
> 1. Use Leveugle's formula with $p = 0.5$, $e = 0.02$ and $t = 1.96$, again writing $A$ for $e^2 (N-1)/(t^2 p(1-p))$ and rounding $n$ up:
>
>    $$
>    \begin{aligned}
>    A &= \frac{0.0004 \times 19{,}999}{0.9604} = 8.33,\\
>    n &= \frac{N}{1 + A} = \frac{20{,}000}{9.33} = 2144.
>    \end{aligned}
>    $$
>
> 2. With $x = 0$ the Wilson interval is $[0,\; z^2/(n + z^2)]$:
>
>    $$
>    \frac{3.8415}{2144 + 3.8415} = 0.0018.
>    $$
>
> 3. Zero wrong allows in 2144 injections bound the rate below about 0.18% at 95% confidence, for this fault model; the planned two-point margin was a worst case, and the observed count gives a much tighter bound.

[The lab chapter](/lab-fault-campaign-on-the-pmp-checker) runs a census and a sampled campaign on a PMP check unit in RTL simulation and reads its counts with the intervals of this chapter.

## Sources {#sources}

- Wilson, "Probable Inference, the Law of Succession, and Statistical Inference", Journal of the American Statistical Association, 1927.
- Clopper and Pearson, "The Use of Confidence or Fiducial Limits Illustrated in the Case of the Binomial", Biometrika, 1934.
- McNemar, "Note on the Sampling Error of the Difference Between Correlated Proportions or Percentages", Psychometrika, 1947.
- Brown, Cai and DasGupta, "Interval Estimation for a Binomial Proportion", Statistical Science, 2001.
- Leveugle, Calvez, Maistri and Vanhauwaert, "Statistical Fault Injection: Quantified Error and Confidence", Design, Automation and Test in Europe (DATE), 2009.
- NIST/SEMATECH e-Handbook of Statistical Methods, the chapters on proportions of defectives and on comparing two proportions.
- Larmann, Aljuffri, Marotzke, Garza, Hamdioui and Taouil, "The PMP Snapshot Engine: Fast and Fault-Resilient PMP Reconfiguration for RISC-V", DATE, 2026.
