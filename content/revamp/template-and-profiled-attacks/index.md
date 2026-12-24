---
title: "Template Attacks: Profiling a Device With Multivariate Gaussians"
slug: "template-and-profiled-attacks"
date: "2026-12-24"
updated: "2026-12-24"
description: "An attacker who owns a copy of the target device can measure its leakage and its noise in detail, then recover a key from a handful of traces. This chapter builds Gaussian templates on simulated traces, picks points of interest by SNR, shows why a pooled covariance works better, and asks what stops the attack."
tags: [hardware-security, side-channels, power-analysis, template-attack, profiled-attack, points-of-interest, pooled-covariance]
series: "hardware-security"
series_order: 113
teaches: [hws-template-attack, hws-poi-selection, hws-pooled-covariance]
mentions: [hws-snr]
prerequisites: [leakage-assessment-tvla]
merged_from: []
---

[Correlation power analysis](/correlation-power-analysis#noise-floor) needs hundreds of traces because it guesses how the device leaks and then averages the noise away. Some targets do not allow that many runs. A key that is used once, a session key derived at every connection, or a key loaded from memory once per boot gives the attacker one trace or a few, and designers once treated such keys as safe from power analysis.

In 2002, Chari, Rao and Rohatgi of IBM showed otherwise (CHES 2002). Their template attack treats the noise as something to measure. An attacker who owns an identical device first records it thousands of times with values she chooses and stores, for every possible value, the mean trace and the shape of the noise around it. One trace from the target can then be compared with every stored model, and the most likely value wins. They broke an RC4 implementation from a single trace.

This chapter builds a template attack step by step on simulated traces: how to choose the samples that matter, how to model the noise as a multivariate Gaussian, why one shared noise model beats one per value, and how the scores of several traces combine into a ranking of key guesses. No real device is measured.

**Prerequisites:** [leakage assessment](/leakage-assessment-tvla) for testing whether a device leaks at all, the [signal-to-noise ratio](/side-channel-fundamentals#snr) of a sample, and [guessing entropy](/success-rate-key-rank-and-trace-counts#guessing-entropy), the average rank of the true key, which measures every attack here.

## The attacker and her copy of the device {#threat-model}

A template attack is a **profiled attack**: it has two phases, and the first one happens on a device the attacker controls. The threat model has three parts.

1. **A profiling device.** The attacker owns a device of the same model, running the same code, which she can program freely or at least feed keys and inputs of her choice. She records as many traces as she likes from it.
2. **A target device.** She can record a few traces from the target while it uses the secret key, and she knows the input (here the plaintext byte $p$) of each one.
3. **The same measurement.** Probe, amplifier, sampling rate and trigger are the same in both phases, so a sample index means the same moment of the computation on both devices.

The first assumption is the strong one, and it is also the attack's weakness. Two chips of the same model differ slightly because of manufacturing variation, a different supply voltage or temperature, and a new probe position. Choudary and Kuhn (IEEE Transactions on Information Forensics and Security, 2018) found that profiling on one device and attacking another can substantially reduce the success of a template attack, and that differences in the DC level of the traces between devices, and even between measurement campaigns on one device, are a significant cause. Evaluators who use template attacks to bound the security of a product therefore profile on more than one device where they can.

In return the attacker gets the strongest attack the traces allow: Chari and his co-authors called template attacks the strongest form of side-channel attack in an information-theoretic sense. That holds when the noise really is Gaussian and the templates are estimated without error; with a finite profiling set, how the templates are estimated decides how close the attack comes to that bound, as the [profiling budget](#evaluation) below shows.

<Quiz id="q1" />

## Profiling, then attack {#phases}

Figure 1 shows the two phases. In the **profiling phase** the attacker sets the key $k$ and the plaintext $p$ on her copy, so she knows the targeted intermediate $v = S(p \oplus k)$ of every trace, where $S$ is the [AES S-box](/aes-inside-out#sbox). She groups the traces by $v$, finds the samples where $v$ makes a difference, and summarises each group by a mean vector and a noise covariance. These summaries are the **templates**.

In the **attack phase** she records a few traces from the target with known plaintexts. Each key guess $g$ predicts the intermediate $S(p_i \oplus g)$ of every trace, so it says which template each trace should match. The guess whose predictions fit the traces best is ranked first.

![Two columns. Left, profiling on the clone: set k and p and record many traces, group the traces by v = S(p xor k), pick points of interest by SNR, and store templates, a mean per value and a pooled covariance. An arrow carries the templates to the right column, the attack on the target: record a few traces with known p, add log-likelihoods for every key guess, rank the guesses best first.](figures/phases.svg)

*Figure 1. The two phases of a template attack. Only the right column touches the target.*

Because the templates are indexed by the value $v$ and the profiling keys are random, the same templates serve against any key, and against any byte position that runs the same instructions.

## A simulated device {#device}

All traces in this chapter come from a small model with 30 samples per trace. The intermediate $v$ leaks at three samples, each with its own weighting of the bits:

$$
\begin{aligned}
t_{12} &= \tfrac12\,\mathrm{HW}(v) + n_{12},\\
t_{13} &= \mathrm{HW}(v_{\mathrm{lo}}) + \tfrac14\,\mathrm{HW}(v_{\mathrm{hi}}) + n_{13},\\
t_{14} &= \tfrac14\,\mathrm{HW}(v_{\mathrm{lo}}) + \mathrm{HW}(v_{\mathrm{hi}}) + n_{14},
\end{aligned}
$$

where $v_{\mathrm{lo}}$ and $v_{\mathrm{hi}}$ are the low and high nibble of $v$ and every other sample is noise alone. Sample 12 follows the [Hamming weight model](/why-power-leaks#hw-hd). Samples 13 and 14 weigh the two halves of the byte differently, as happens when the wires of one half carry more capacitance. Real bits rarely weigh exactly the same, and a template learns the weights without being told them.

The noise has standard deviation $\sigma = 1.5$ at every sample, and neighbouring samples share most of it: each sample keeps 0.8 of the previous sample's noise and adds fresh noise, so two samples $d$ apart have noise correlation $0.8^{d}$. Correlated noise is what real traces show, because supply ripple and switching from unrelated logic last longer than one sample.

For $v = \mathtt{0x0f}$ the noise-free values at samples 12, 13 and 14 are $2$, $4$ and $1$; for $v = \mathtt{0xf0}$ they are $2$, $1$ and $4$. The two values have the same Hamming weight, so sample 12 cannot separate them, but samples 13 and 14 can.

The simulator is a small Python module, `templates`, which also holds the SNR, template and scoring functions used later in the chapter. Every program below imports it, so save it in the same folder.

<details><summary>Full program</summary>

```python title="templates.py" id="templates-full"
"""A simulated device, SNR per sample, and Gaussian templates with a pooled covariance (numpy only)."""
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
INV_SBOX = np.argsort(SBOX)
assert SBOX[0x00] == 0x63 and SBOX[0x53] == 0xED     # two entries of the FIPS 197 table
SAMPLES, SIGMA, RHO = 30, 1.5, 0.8                   # samples per trace, noise std, neighbour correlation
LO, HI = [1, 1, 1, 1, 0.25, 0.25, 0.25, 0.25], [0.25, 0.25, 0.25, 0.25, 1, 1, 1, 1]
WEIGHTS = {12: [0.5] * 8, 13: LO, 14: HI}            # how strongly each bit of v moves samples 12, 13, 14


def leak(values, w):
    """Weighted sum of the bits of each byte (bit 0 first)."""
    return ((values[:, None] >> np.arange(8)) & 1) @ np.array(w)


def noise(n, rng):
    """Gaussian noise with standard deviation SIGMA; each sample keeps RHO of the previous one."""
    e = rng.normal(0.0, SIGMA, (n, SAMPLES))
    for j in range(1, SAMPLES):
        e[:, j] = RHO * e[:, j - 1] + np.sqrt(1 - RHO ** 2) * e[:, j]
    return e


def device(pts, keys, rng, masked=False):
    """Traces of v = S(p ^ k). Unmasked: v leaks at samples 12-14.
    Masked: a fresh random mask m per trace; v ^ m leaks at sample 13 and m at sample 14."""
    v = SBOX[pts ^ keys]
    T = noise(len(pts), rng)
    if not masked:
        for j, w in WEIGHTS.items():
            T[:, j] += leak(v, w)
        return T
    m = rng.integers(0, 256, len(pts))
    T[:, 13] += leak(v ^ m, LO)
    T[:, 14] += leak(m, HI)
    return T, m


def profile_set(per_value, rng, masked=False):
    """Profiling on the clone: per_value traces for every value of v, each with a fresh random key."""
    v = rng.permutation(np.repeat(np.arange(256), per_value))
    keys = rng.integers(0, 256, len(v))
    out = device(INV_SBOX[v] ^ keys, keys, rng, masked)
    return (out, v) if not masked else (out[0], v, out[1])


def snr(T, labels, C=256):
    """Variance of the class means over the mean variance inside a class, at every sample."""
    means = np.array([T[labels == c].mean(axis=0) for c in range(C)])
    noise_var = np.array([T[labels == c].var(axis=0) for c in range(C)])
    return means.var(axis=0) / noise_var.mean(axis=0)


def build(X, labels, C=256):
    """Templates: one mean vector per class, the per-class covariances and their pooled average."""
    means = np.array([X[labels == c].mean(axis=0) for c in range(C)])
    covs = np.array([np.cov(X[labels == c], rowvar=False) for c in range(C)])
    resid = X - means[labels]
    pooled = resid.T @ resid / (len(X) - C)
    return means, covs, pooled


def loglik(X, means, cov):
    """log f(x | c) up to a constant, for every trace x (rows) and class c (columns).
    cov is one pooled matrix, or one matrix per class."""
    covs = cov if cov.ndim == 3 else cov[None]
    L = np.empty((len(X), len(means)))
    for c in range(len(means)):
        S = covs[c % len(covs)]
        d = X - means[c]
        maha = np.einsum("ij,ij->i", d, np.linalg.solve(S, d.T).T)
        L[:, c] = -0.5 * maha - 0.5 * np.linalg.slogdet(S)[1]
    return L


def key_scores(L, pts, cls=None):
    """For every key guess g: the sum over traces of log f(x_i | class of S(p_i ^ g)).
    cls maps a value of v to its template class (None: one class per value)."""
    rows = np.arange(len(pts))
    out = np.empty(256)
    for g in range(256):
        v = SBOX[pts ^ g]
        out[g] = L[rows, v if cls is None else cls[v]].sum()
    return out


def rank(scores, key):
    """Position of the true key when guesses are sorted by score, best first (1 = top).
    Guesses tied with the true key share the positions: each tie counts as half a place."""
    ties = (scores == scores[key]).sum() - 1
    return float((scores > scores[key]).sum() + 1 + ties / 2)
```

</details>

## A template for one sample {#gaussian}

Start with a single sample and two possible values, A and B. On her copy the attacker records many traces for each value and finds that the sample averages $\mu_A = 2$ for A and $\mu_B = 4$ for B, with the same noise standard deviation $\sigma = 1$. Her template for each value is the normal distribution with that mean and standard deviation, and its density says how likely a measured sample $x$ is if the device processed that value:

$$
f(x \mid c) = \frac{1}{\sigma\sqrt{2\pi}}\, \exp\!\left(-\frac{(x-\mu_c)^2}{2\sigma^2}\right).
$$

Densities of independent traces multiply, so it is easier to work with their logarithms, which add. With equal $\sigma$ the factor in front is the same for both values and can be dropped, leaving the **log-likelihood score** $-\frac{(x-\mu_c)^2}{2\sigma^2}$.

Suppose the target gives $x = 3.4$. The scores are

$$
\begin{aligned}
\text{A:}\quad -\tfrac12(3.4-2)^2 &= -0.98,\\
\text{B:}\quad -\tfrac12(3.4-4)^2 &= -0.18 .
\end{aligned}
$$

B scores higher by 0.80, so B is $e^{0.8} = 2.23$ times as likely as A. With equal prior probabilities, choosing the value with the highest likelihood is the decision that makes the fewest errors.

**Two traces and two key guesses.** Now let the class of each trace depend on the key guess, as it does in a real attack. Guess $g_1$ predicts that trace 1 came from A and trace 2 from B; guess $g_2$ predicts the opposite. The traces are $x_1 = 3.4$ and $x_2 = 3.9$. Adding the scores of both traces gives

$$
\begin{aligned}
g_1:\quad -0.98 - \tfrac12(3.9-4)^2 &= -0.985,\\
g_2:\quad -0.18 - \tfrac12(3.9-2)^2 &= -1.985 .
\end{aligned}
$$

Guess $g_1$ wins by 1.0 although trace 1 on its own favoured B. Every further trace adds its own score, and a wrong guess keeps paying for traces it predicts badly.

If the two templates had different standard deviations, the term $-\ln \sigma_c$ would differ between them and would have to stay in the score.

<Quiz id="q2" />

## Several samples and correlated noise {#multivariate}

One sample wastes information when the value leaks at several. The template for $m$ chosen samples is a multivariate normal distribution with a mean vector $\boldsymbol\mu_c$ and a covariance matrix $\boldsymbol\Sigma_c$:

$$
\begin{aligned}
\ln f(\mathbf{x} \mid c) = &-\tfrac12\, d_c^2(\mathbf{x}) - \tfrac12 \ln\lvert\boldsymbol\Sigma_c\rvert\\
&- \tfrac{m}{2}\ln 2\pi,
\end{aligned}
$$

$$
d_c^2(\mathbf{x}) = (\mathbf{x}-\boldsymbol\mu_c)^{\mathsf T}\,\boldsymbol\Sigma_c^{-1}\,(\mathbf{x}-\boldsymbol\mu_c) .
$$

The quantity $d_c^2$ is the squared **Mahalanobis distance** between the trace and the template mean. It measures distance in units of the noise, along the directions in which the noise actually spreads.

Correlated noise changes which template is nearer. Take two samples whose noise has standard deviation 1 each and correlation 0.8, so

$$
\begin{aligned}
\boldsymbol\Sigma &= \begin{pmatrix} 1 & 0.8 \\ 0.8 & 1 \end{pmatrix},\\
\boldsymbol\Sigma^{-1} &= \frac{1}{0.36}\begin{pmatrix} 1 & -0.8 \\ -0.8 & 1 \end{pmatrix}.
\end{aligned}
$$

Template A has mean $(0, 0)$, template B has mean $(1, 0)$, and the trace is $\mathbf{x} = (0.6, 0.6)$. In ordinary Euclidean distance B is nearer: the squared distances are $0.6^2 + 0.6^2 = 0.72$ to A and $0.4^2 + 0.6^2 = 0.52$ to B. With the covariance, a deviation $(a, b)$ from a template mean has $d^2 = (a^2 + b^2 - 1.6\,ab)/0.36$. The deviation from A is $(0.6, 0.6)$ and from B it is $(-0.4, 0.6)$, so

$$
\begin{aligned}
d_A^2 &= \frac{0.36 + 0.36 - 2(0.8)(0.36)}{0.36} = 0.40,\\
d_B^2 &= \frac{0.16 + 0.36 - 2(0.8)(-0.24)}{0.36} = 2.51 .
\end{aligned}
$$

A is far more likely. Relative to A, both samples are 0.6 too high, which is exactly what positively correlated noise produces: whatever pushes one sample up pushes the other up too. Relative to B, the first sample is low while the second is high, a combination the noise rarely produces. Figure 2 draws the two noise ellipses.

![Two samples on the axes. Template A has mean (0, 0) and template B mean (1, 0); each is surrounded by a noise ellipse tilted at 45 degrees, because the noise of the two samples has correlation 0.8. The trace x = (0.6, 0.6) lies inside A's ellipse and outside B's, although it is closer to B in a straight line. A table gives the squared distances: Euclidean 0.72 to A and 0.52 to B, Mahalanobis 0.40 to A and 2.51 to B.](figures/mahalanobis.svg)

*Figure 2. The same trace is nearer to B by a ruler and nearer to A once the noise correlation is taken into account.*

The same effect works in the attacker's favour when two values differ in opposite directions at two samples, as $\mathtt{0x0f}$ and $\mathtt{0xf0}$ do at samples 13 and 14. Correlated noise moves both samples together, while the difference between the two values runs across that direction, so the noise hides it less.

**Problem.** For two templates with the same covariance, Chari and his co-authors give the error probability of the maximum-likelihood decision between them as $P = \tfrac12\,\mathrm{erfc}\big(\Delta/(2\sqrt2)\big)$, where $\Delta$ is the Mahalanobis distance between the two means. In the simulated device, how often does one trace at samples 12 to 14 confuse $\mathtt{0x0f}$ with $\mathtt{0xf0}$? Compare with the same device if its noise were independent from sample to sample.

> [!SOLUTION] Show solution
> 1. The difference of the means at samples 12, 13 and 14 is $\mathbf{d} = (2-2,\ 4-1,\ 1-4) = (0, 3, -3)$.
> 2. The noise covariance is $\boldsymbol\Sigma = \sigma^2 \mathbf{R}$ with $\sigma^2 = 2.25$ and correlations $\mathbf{R}_{ij} = 0.8^{|i-j|}$. For this pattern the inverse has a simple form:
>
>    $$
>    \mathbf{R}^{-1} = \tfrac{1}{0.36}\left(\begin{smallmatrix} 1 & -0.8 & 0 \\ -0.8 & 1.64 & -0.8 \\ 0 & -0.8 & 1 \end{smallmatrix}\right).
>    $$
>
> 3. Only the last two entries of $\mathbf{d}$ are non-zero, so
>
>    $$
>    \begin{aligned}
>    \mathbf{d}^{\mathsf T}\mathbf{R}^{-1}\mathbf{d}
>    &= \tfrac{1}{0.36}\big(9(1.64) + 9\\
>    &\qquad + 2(-0.8)(3)(-3)\big)\\
>    &= \tfrac{1}{0.36}(14.76 + 9 + 14.4)\\
>    &= 106 .
>    \end{aligned}
>    $$
>
> 4. Dividing by $\sigma^2$ gives $\Delta^2 = 106/2.25 = 47.1$, so $\Delta = 6.86$ and
>
>    $$
>    P = \tfrac12\,\mathrm{erfc}\!\left(\frac{6.86}{2\sqrt2}\right) = 0.00030 ,
>    $$
>
>    about 3 confusions in 10000 traces.
> 5. With independent noise, $\Delta^2 = (9 + 9)/2.25 = 8$, $\Delta = 2.83$ and $P = \tfrac12\,\mathrm{erfc}(1) = 0.079$, about 8 in 100. Ignoring the correlation would throw away most of what the two samples reveal about these two values.

<Quiz id="q3" />

## Choosing the points of interest {#poi}

A real trace has thousands of samples, and most of them carry nothing about $v$. A full covariance matrix over all of them would need more traces per value than samples to be invertible, and it would be slow to use. The first profiling step is therefore to pick a few **points of interest** (POIs), the samples where $v$ makes a difference.

Chari and his co-authors chose the samples where the mean traces of different values differ most. Choudary and Kuhn (CARDIS 2013) compared that difference of means with measures that also divide by the noise, among them the [signal-to-noise ratio](/side-channel-fundamentals#snr), and found that on their microcontroller the two picked very similar samples. This chapter uses the SNR, computed at every sample $j$ from the profiling traces grouped by $v$:

$$
\mathrm{SNR}(j) = \frac{\mathrm{Var}_c\big(\hat\mu_c[j]\big)}{\mathrm{Mean}_c\big(\hat\sigma_c^2[j]\big)} ,
$$

the variance of the 256 group means over the average variance inside a group. In the simulated device the true values are $0.5/2.25 = 0.22$ at sample 12 and $1.0625/2.25 = 0.47$ at samples 13 and 14, and zero everywhere else.

The program below profiles the copy with 20 traces for each of the 256 values of $v$, estimates the SNR, keeps the three best samples and builds the templates there.

```python title="profiling.py"
import numpy as np
from templates import profile_set, snr, build

rng = np.random.default_rng(2026)                    # fixed seed
T, v = profile_set(20, rng)                          # 20 traces for each of the 256 values of v
s = snr(T, v)
print(f"{len(T)} profiling traces of {T.shape[1]} samples")
print("SNR at samples 10-16:", " ".join(f"{x:.3f}" for x in s[10:17]))
print(f"largest SNR elsewhere: {np.delete(s, [12, 13, 14]).max():.3f}")
poi = sorted(int(j) for j in np.argsort(s)[-3:])     # the three samples with the highest SNR
print("points of interest:", poi)
means, covs, pooled = build(T[:, poi], v)
for c in (0x00, 0x0F, 0xF0, 0xFF):
    print(f"template mean, v = 0x{c:02x}:", " ".join(f"{x:5.2f}" for x in means[c]))
sd = np.sqrt(np.diag(pooled))
print("pooled noise std:", " ".join(f"{x:.2f}" for x in sd))
print("pooled noise correlation:")
for row in pooled / np.outer(sd, sd):
    print("  " + " ".join(f"{x:.2f}" for x in row))
```

```text id="profiling-out" output-of="profiling"
5120 profiling traces of 30 samples
SNR at samples 10-16: 0.048 0.046 0.303 0.571 0.579 0.058 0.058
largest SNR elsewhere: 0.059
points of interest: [12, 13, 14]
template mean, v = 0x00: -0.16  0.23  0.31
template mean, v = 0x0f:  2.18  3.70  0.97
template mean, v = 0xf0:  2.25  0.97  3.59
template mean, v = 0xff:  3.75  4.91  5.08
pooled noise std: 1.49 1.50 1.48
pooled noise correlation:
  1.00 0.80 0.65
  0.80 1.00 0.81
  0.65 0.81 1.00
```

The three leaking samples stand out clearly (Figure 3). The samples without signal do not show an SNR of zero. Each group mean comes from only 20 traces, so it still carries noise of variance $\tfrac{1}{20}\sigma^2$. The variance inside a group, computed by dividing by 20, averages $\tfrac{19}{20}\sigma^2$. Their ratio settles near $1/19 = 0.053$, the **estimation floor**. With $n$ traces per value it is $1/(n-1)$. The estimates at the leaking samples sit above the true values by about the same amount plus sampling scatter. A sample counts as a candidate POI only when it rises clearly above the floor.

![SNR estimated from 5120 profiling traces at samples 0 to 29. Every sample sits near 0.05 except samples 12, 13 and 14, marked in red, which reach about 0.30, 0.57 and 0.58.](figures/snr.svg)

*Figure 3. Estimated SNR along the trace. The three red samples are the points of interest; the flat level elsewhere is the estimation floor.*

**How many POIs.** More samples give more information, but every POI adds a row and a column to each covariance matrix, which must be estimated from the profiling traces. Rechberger and Oswald proposed taking at most one sample per clock cycle, on the reasoning that neighbouring samples repeat the same information. Choudary and Kuhn tested that guideline on a microcontroller and found it was not optimal: with a well-estimated covariance, keeping many samples per clock cycle gained more than one bit of guessing entropy when only a few attack traces were available.

The simulated device shows why. Samples 11 and 15 have no signal at all, yet their noise is strongly correlated with that of samples 12 and 14. A template that includes them learns how much of the noise at the leaking samples it can predict from their neighbours, and subtracts it. The SNR judges each sample alone and cannot see this; the [evaluation](#evaluation) below measures how much it helps.

> [!DEEPER] Going deeper
> **Projections instead of samples.** Archambeau, Peeters, Standaert and Quisquater (CHES 2006) replaced sample selection by principal component analysis: they compute the principal directions of the 256 mean traces, which point where the means differ most, and project every trace onto the first few of them. Choudary and Kuhn added Fisher's linear discriminant analysis (LDA), which picks the directions that maximise the spread of the means relative to the pooled noise, and so also accounts for noise correlation. On their 8-bit microcontroller, PCA and LDA with only 4 dimensions gave the best results overall, and LDA was the best choice when only a few attack traces were available.

<Quiz id="q4" />

## Building the templates and pooling the covariance {#pooled}

At the three POIs the template of value $c$ is the mean vector $\hat{\boldsymbol\mu}_c$ of its 20 traces and a covariance matrix. The output above prints four of the 256 means. They lie near the noise-free values $(0, 0, 0)$, $(2, 4, 1)$, $(2, 1, 4)$ and $(4, 5, 5)$; each is an average of 20 noisy traces, so it is off by about $1.5/\sqrt{20} = 0.34$ in each coordinate.

Figure 4 plots the template means of all 256 values at samples 13 and 14, estimated from a larger profiling set so that their structure is visible. They fall into 25 clusters, one for each pair of nibble weights. Values in the same cluster leak identically, so no template can separate them from one trace; the plaintexts of further traces do that. The 70 values of Hamming weight 4 lie in five different clusters, which is why templates for the 9 Hamming weights would throw information away.

![Scatter plot of the 256 template means at sample 13 (across) and sample 14 (up), estimated from 200 profiling traces per value. The dots form 25 clusters on a tilted grid, one for each pair of Hamming weights of the low and high nibble. The 70 values with Hamming weight 4, in red, fall into five separate clusters along one diagonal.](figures/means.svg)

*Figure 4. Template means of the 256 values of $v$ at samples 13 and 14. Red values share one Hamming weight but leak differently.*

**One covariance per value, or one for all.** Chari and his co-authors estimated a separate covariance $\boldsymbol\Sigma_c$ for every value. With 3 POIs, one covariance matrix has 6 distinct entries, so 256 of them hold 1536 numbers, each matrix estimated from just 20 traces. A covariance matrix over $m$ POIs is even singular unless it is estimated from more than $m$ traces.

The noise, however, is the part of a trace that does not depend on $v$. If the noise is the same for every value, which is the usual case once the mean has been subtracted, all 256 matrices estimate the same thing. The **pooled covariance** averages them, using the deviations of every trace from its own group mean:

$$
\begin{aligned}
\hat{\boldsymbol\Sigma}_{\text{pooled}} &= \frac{1}{N - C}\sum_{c}\ \sum_{i \in c} \mathbf{e}_i\,\mathbf{e}_i^{\mathsf T},\\
\mathbf{e}_i &= \mathbf{x}_i - \hat{\boldsymbol\mu}_c \quad (i \in c),
\end{aligned}
$$

with $N = 5120$ traces and $C = 256$ groups, so the divisor is $5120 - 256 = 4864$ (one degree of freedom per group is used up by its mean). The 6 entries now come from all 5120 traces. In the output the pooled estimate gives standard deviations of 1.48 to 1.50 against the true 1.5, and correlations of 0.80 and 0.81 between neighbours and 0.65 two samples apart, against the true 0.8 and $0.8^2 = 0.64$.

Choudary and Kuhn made pooling the centre of their efficient template attack. They argued that the covariance mainly describes how noise is correlated across samples and so should not depend on the value, and found that pooling gave better results than per-value covariances on their device even though a formal test rejected exactly equal covariances. If a device's noise did depend on the value (for example, if one value switched on a noisy circuit, or if the value is masked, so that the two shares' samples co-vary differently for different values), per-value covariances would carry information that pooling discards, but only with enough traces to estimate them.

<Quiz id="q5" />

## Scoring key guesses {#scoring}

In the attack phase the attacker has $N$ traces $\mathbf{x}_i$ at the POIs, with plaintext bytes $p_i$. A key guess $g$ predicts the intermediate $v_i(g) = S(p_i \oplus g)$ of each trace, and its score is the sum of the log-likelihoods of the traces under the predicted templates:

$$
\mathrm{score}(g) = \sum_{i=1}^{N} \ln f\big(\mathbf{x}_i \mid v_i(g)\big) .
$$

With the pooled covariance the determinant term is the same for every template and drops out, so the score is $-\tfrac12 \sum_i d^2_{v_i(g)}(\mathbf{x}_i)$ plus a constant: the guess whose predicted means are closest to the traces, measured in noise units, wins. The core of the computation is short:

```python id="score-core"
def loglik(X, means, cov):
    """log f(x | c) up to a constant, for every trace x (rows) and class c (columns).
    cov is one pooled matrix, or one matrix per class."""
    covs = cov if cov.ndim == 3 else cov[None]
    L = np.empty((len(X), len(means)))
    for c in range(len(means)):
        S = covs[c % len(covs)]
        d = X - means[c]
        maha = np.einsum("ij,ij->i", d, np.linalg.solve(S, d.T).T)
        L[:, c] = -0.5 * maha - 0.5 * np.linalg.slogdet(S)[1]
    return L


def key_scores(L, pts, cls=None):
    """For every key guess g: the sum over traces of log f(x_i | class of S(p_i ^ g)).
    cls maps a value of v to its template class (None: one class per value)."""
    rows = np.arange(len(pts))
    out = np.empty(256)
    for g in range(256):
        v = SBOX[pts ^ g]
        out[g] = L[rows, v if cls is None else cls[v]].sum()
    return out
```

The first function scores every trace against all 256 templates once. The second reads, for each guess, the entry of the template that the guess predicts for each trace and adds them up. The attack below uses the templates built above against a target whose key byte is $\mathtt{0x2b}$.

```python title="attack.py"
import numpy as np
from templates import device, profile_set, build, loglik, key_scores, rank

rng = np.random.default_rng(2026)                    # the same seed and profiling set as before
T, v = profile_set(20, rng)
POI = [12, 13, 14]
means, covs, pooled = build(T[:, POI], v)
KEY, N = 0x2B, 20                                    # the target's key byte, unknown to the attacker
pts = rng.integers(0, 256, N)                        # known plaintext bytes
X = device(pts, np.full(N, KEY), rng)[:, POI]        # one trace per encryption, at the POIs
L = loglik(X, means, pooled)                         # row i: log f(x_i | v) for all 256 values of v
for n in (1, 2, 5, 10, 20):
    s = key_scores(L[:n], pts[:n])
    best = np.argsort(s)[::-1][:3]
    print(f"{n:2d} traces: true key at rank {rank(s, KEY):5.1f}; best "
          + ", ".join(f"0x{g:02x} ({s.max() - s[g]:.1f} behind)" for g in best))
```

```text id="attack-out" output-of="attack"
 1 traces: true key at rank  68.0; best 0x5f (0.0 behind), 0xc9 (0.0 behind), 0xcd (0.0 behind)
 2 traces: true key at rank  13.0; best 0x10 (0.0 behind), 0x66 (0.1 behind), 0xcb (0.1 behind)
 5 traces: true key at rank   4.0; best 0xec (0.0 behind), 0x77 (1.1 behind), 0x35 (1.5 behind)
10 traces: true key at rank   1.0; best 0x2b (0.0 behind), 0xfa (10.8 behind), 0x10 (11.6 behind)
20 traces: true key at rank   1.0; best 0x2b (0.0 behind), 0x48 (20.9 behind), 0x50 (21.9 behind)
```

One trace narrows the key only to the guesses that put $v$ in the right cluster of Figure 4, and many guesses tie near the top. Each further trace, with a new plaintext, splits those guesses differently. At 10 traces the true key leads by 10.8 in log-likelihood, a likelihood ratio of $e^{10.8} \approx 49000$ over the runner-up, and at 20 traces the lead has roughly doubled, since every trace adds a similar amount of evidence.

Because the scores are log-likelihoods, they turn into probabilities: with equal priors, $P(g \mid \text{traces}) = e^{\mathrm{score}(g)} / \sum_{h} e^{\mathrm{score}(h)}$. CPA correlations have no such meaning. Probabilities per key byte are what [full-key rank estimation](/success-rate-key-rank-and-trace-counts#full-key-rank) combines across the 16 bytes of an AES key.

> [!DEEPER] Going deeper
> **Why logarithms, and a faster score.** Choudary and Kuhn pointed out two numerical traps of the textbook formula with many POIs: the exponential in the density underflows in double precision once $\tfrac12 d_c^2$ grows past about 710 ($e^x$ is only safe for $|x| < 710$). It first loses precision and, past about 745, becomes exactly 0, so every template gets likelihood 0. The determinant, a product of eigenvalues, can overflow. Working with log-likelihoods and the log-determinant avoids both. With a pooled covariance they went further. Expanding $d_c^2(\mathbf{x})$ gives $\mathbf{x}^{\mathsf T}\boldsymbol\Sigma^{-1}\mathbf{x} - 2\boldsymbol\mu_c^{\mathsf T}\boldsymbol\Sigma^{-1}\mathbf{x} + \boldsymbol\mu_c^{\mathsf T}\boldsymbol\Sigma^{-1}\boldsymbol\mu_c$, and the first term is the same for every template. The remaining score $\boldsymbol\mu_c^{\mathsf T}\boldsymbol\Sigma^{-1}\mathbf{x} - \tfrac12\boldsymbol\mu_c^{\mathsf T}\boldsymbol\Sigma^{-1}\boldsymbol\mu_c$ is linear in the trace, and its coefficients are computed once. For 125 POIs and up to 1000 attack traces, their guessing-entropy evaluation took about 3.5 days with the quadratic score and 30 minutes with the linear one.
>
> **Averaging attack traces.** When the target processes the same value several times, the attacker may average those traces before scoring. Choudary and Kuhn showed that adding the log-likelihoods of the individual traces is at least as good and is better with per-value covariances, because averaging discards what the spread of the attack traces says about the noise. In this chapter every trace has its own plaintext, so averaging is not even possible.

<Quiz id="q6" />

## How well it works, and what the choices cost {#evaluation}

One attack is one random draw. To compare variants, the next program repeats the attack 200 times, each time on fresh target traces, and reports the [guessing entropy](/success-rate-key-rank-and-trace-counts#guessing-entropy) and the [success rate](/success-rate-key-rank-and-trace-counts#success-rate) at 10 traces. All variants use the same profiling set of 20 traces per value and the same attack traces. They differ in one choice each: the pooled covariance, per-value covariances, a diagonal covariance that treats the samples as independent, templates for the 9 Hamming weights of $v$ instead of its 256 values, and a pooled covariance over five samples, 11 to 15.

<details><summary>Full program</summary>

```python title="campaign.py"
import numpy as np
from templates import HW, device, profile_set, build, loglik, key_scores, rank

rng = np.random.default_rng(2026)                    # the same profiling set as before
T, v = profile_set(20, rng)
KEY, R, NA = 0x2B, 200, (1, 2, 5, 10, 20, 50)        # key, attacks per variant, attack trace counts
VARIANTS = [("pooled", [12, 13, 14]), ("per-class", [12, 13, 14]), ("diagonal", [12, 13, 14]),
            ("9 HW classes", [12, 13, 14]), ("pooled", [11, 12, 13, 14, 15])]
print("variant       samples  GE at", " ".join(f"{n:5d}" for n in NA), "traces  SR at 10")
GE = []
for kind, poi in VARIANTS:
    lab, C = (HW[v], 9) if kind == "9 HW classes" else (v, 256)
    means, covs, pooled = build(T[:, poi], lab, C)
    cov = {"per-class": covs, "diagonal": np.diag(np.diag(pooled))}.get(kind, pooled)
    att = np.random.default_rng(7)                   # the same attack traces for every variant
    ranks = np.zeros((R, len(NA)))
    for r in range(R):
        pts = att.integers(0, 256, NA[-1])
        L = loglik(device(pts, np.full(NA[-1], KEY), att)[:, poi], means, cov)
        ranks[r] = [rank(key_scores(L[:n], pts[:n], HW if C == 9 else None), KEY) for n in NA]
    GE.append(ranks.mean(axis=0))
    print(f"{kind:13s} {poi[0]}-{poi[-1]}    " + " ".join(f"{g:5.1f}" for g in GE[-1])
          + f"         {(ranks[:, 3] == 1).mean():.2f}")
```

</details>

```text id="campaign-out" output-of="campaign"
variant       samples  GE at     1     2     5    10    20    50 traces  SR at 10
pooled        12-14     62.1  39.2  12.0   2.7   1.0   1.0         0.69
per-class     12-14     67.6  47.8  22.6   6.6   1.4   1.0         0.53
diagonal      12-14     79.0  66.9  37.0  15.6   4.0   1.0         0.30
9 HW classes  12-14     93.4  78.2  45.7  22.3   7.2   1.3         0.12
pooled        11-15     49.5  25.6   5.0   1.1   1.0   1.0         0.92
```

At 10 traces (Figure 5) the pooled templates leave the key at an average rank of 2.7 and find it first in 69% of the attacks. Per-value covariances, estimated from 20 traces each, are noisier and reach only 6.6. The diagonal covariance ignores the noise correlation and falls to 15.6, the same loss Chari and his co-authors saw when they first treated their points independently. Templates for the 9 Hamming weights merge the clusters of Figure 4 and do worst, at 22.3. Adding samples 11 and 15, which have no signal, brings the rank to 1.1 and the success rate to 92%, because their noise helps cancel the noise at the leaking samples.

![Average rank of the true key over 200 simulated attacks, on a base-2 logarithmic axis from 1 to 128, for 1 to 50 attack traces. All five curves fall towards rank 1. The pooled templates on samples 11 to 15 fall fastest, then pooled on 12 to 14, per-class covariances, the diagonal covariance and the nine Hamming-weight classes, which is slowest.](figures/ge.svg)

*Figure 5. Guessing entropy of five template variants. The curves keep their order until they meet at rank 1.*

**The profiling budget.** The second program fixes 10 attack traces and varies the number of profiling traces per value from 5 to 200, with pooled and with per-value covariances.

<details><summary>Full program</summary>

```python title="budget.py"
import numpy as np
from templates import device, profile_set, build, loglik, key_scores, rank

KEY, R, POI = 0x2B, 200, [12, 13, 14]                # key, attacks, points of interest
BUDGET = (5, 10, 20, 50, 200)                        # profiling traces per value of v
print("per value  profiling traces  GE pooled  GE per-class   (10 attack traces)")
rows = []
for per in BUDGET:
    T, v = profile_set(per, np.random.default_rng(2026))
    means, covs, pooled = build(T[:, POI], v)
    ge = []
    for cov in (pooled, covs):
        att = np.random.default_rng(7)               # the same attacks as in the campaign
        ranks = []
        for r in range(R):
            pts = att.integers(0, 256, 50)
            X = device(pts, np.full(50, KEY), att)[:10, POI]
            ranks.append(rank(key_scores(loglik(X, means, cov), pts[:10]), KEY))
        ge.append(np.mean(ranks))
    rows.append(ge)
    print(f"{per:9d}  {len(T):16d}  {ge[0]:9.2f}  {ge[1]:12.2f}")
```

</details>

```text id="budget-out" output-of="budget"
per value  profiling traces  GE pooled  GE per-class   (10 attack traces)
        5              1280       5.09         66.70
       10              2560       3.12         15.74
       20              5120       2.71          6.61
       50             12800       1.94          2.26
      200             51200       1.99          2.13
```

With 5 traces per value, a per-value covariance is estimated from 5 points in 3 dimensions and is nearly useless: the key sits at rank 66.70 on average, a quarter of the way down the list. The pooled covariance, estimated from all 1280 traces, already gives 5.09. The two curves meet only at 50 traces per value and more (Figure 6), where both are limited by the 10 attack traces. Pooling matters most when profiling traces are scarce, which is the usual situation.

![Average rank of the true key after 10 attack traces, on a base-2 logarithmic axis, for 5 to 200 profiling traces per value. With a pooled covariance (blue) the rank is 5.1 at 5 traces per value and about 2 from 50 on. With one covariance per class (orange) it starts at 66.7 and only approaches the pooled curve from 50 traces per value.](figures/budget.svg)

*Figure 6. Guessing entropy after 10 attack traces against the profiling budget, for pooled and per-value covariances.*

> [!DEEPER] Going deeper
> **Fewer parameters still.** Schindler, Lemke and Paar (CHES 2005) proposed the stochastic approach: model each sample as a linear function of the bits of $v$ plus noise and fit the bit weights by least squares. The simulated device is exactly of that form, with 9 numbers per sample (a constant and 8 weights) in place of 256 means, so far fewer profiling traces suffice. Gierlichs, Lemke-Rust and Paar (CHES 2006) compared the two and found the stochastic method better with small profiling sets and templates better with large ones, when the leakage is not linear in the bits.
>
> **Guessing entropy in bits.** Choudary and Kuhn report the guessing entropy as $\log_2$ of the average rank, so 0 bits means the value is always found first. This chapter, like the [previous ones](/success-rate-key-rank-and-trace-counts#guessing-entropy), uses the average rank itself.
>
> **Ties.** The `rank` function of this chapter gives a guess that ties with the true key half a place, the expected position under a random tie-break. The [success-rate chapter](/success-rate-key-rank-and-trace-counts#one-attack) counts ties against the key instead, the conservative rule, which gives larger ranks whenever the true key ties with other guesses.

## The RC4 attack of Chari, Rao and Rohatgi {#rc4}

The original paper targeted the key setup of RC4 on a smart card. The setup loop runs once per byte of the 256-byte state, and in each iteration a key byte is loaded, added into an index and used to swap two state bytes, so it influences the power at many cycles. A single trace showed no visible difference between keys, and only averages of several dozen traces with the same key did. A well-designed protocol does not let an attacker repeat the setup with the same key, so the attack had to work from one trace.

1. **Points of interest.** From averaged traces with several keys they picked 42 points per loop iteration.
2. **Univariate first.** Treating the 42 points as independent, with a mean and a standard deviation each, misclassified as much as 35% of traces for key bytes that differ in a few bits.
3. **Multivariate templates.** For 10 deliberately close values of the first key byte, they computed the mean of 2000 traces each and the noise covariance at the same 42 points. Keeping only the most likely value classified the byte correctly 99.3% of the time on average and 98.1% in the worst case.
4. **All 256 values.** Extrapolating pessimistically to 256 competing values, they expected 95.02% correct with one value kept, and 98.67% correct when keeping every value within a factor $e^6$ of the best likelihood, which kept 1.29 values on average.
5. **Extend and prune.** The surviving candidates for the first byte were extended by all 256 values of the second, and templates over 84 points spanning two iterations pruned the pairs. After two iterations, they found only one trace in 16000 in which a wrong first byte survived.

They described two more targets in less detail: a smart card whose DES engine resisted DPA but whose key bytes leaked while a checksum over them was computed, and an SSL accelerator in a closed server whose electromagnetic emanations, picked up 15 feet away, differed clearly between two RSA exponents.

> [!DEEPER] Going deeper
> **The ball heuristic.** Keeping only the best candidate at each step multiplies errors across iterations. Chari and his co-authors instead kept every hypothesis whose likelihood is at least $1/c$ times the best one, which in log terms is a ball of radius $\ln c$ around the best score. With $c = 1$ the attack keeps one candidate; with $c = e^{6}$, $e^{12}$ and $e^{24}$ it keeps a few more and almost never loses the correct one. On their 10 close values, the expected number of candidates kept was 1.041 for $c = e^6$ and 1.842 for $c = e^{24}$, while the correct value survived in 99.81% and 99.95% of traces.

<Quiz id="q7" />

## What stops template attacks, and what it costs {#defences}

**Limiting the number of traces does not.** Protocols that re-key after a few uses, or update the key with a one-way function after every operation, defeat [attacks that average many traces](/differential-power-analysis#defences) with one key. Chari and his co-authors pointed out that such countermeasures may fall to a template attack, depending on how much the key contaminates a single trace, because the attacker never needs more than a few traces per key.

**Randomisation and masking.** The first countermeasure they suggested was randomisation: scrambled addresses and data, blinded or [masked](/masking-in-software) key bits, with the attacker unable to control the randomness on her own device. A masked implementation splits $v$ into two shares, $v \oplus m$ and $m$, with a fresh random mask $m$ for every encryption, and processes them at different moments. Each share alone is uniformly distributed whatever $v$ is.

The last program simulates such a device: $v \oplus m$ leaks at sample 13 and $m$ at sample 14, with the same weights and noise as before. It profiles with 20 traces per value and attacks the same key 40 times with up to 5000 traces, in three ways. First-order templates for $v$ ignore the mask. The second never sees a mask and keeps one covariance per Hamming weight of $v$. The third has a programmable copy that reveals each mask during profiling, so she can build templates for both shares and score a trace under value $v$ by averaging the joint density over all 256 masks.

<details><summary>Full program</summary>

```python title="masked.py"
import numpy as np
from templates import HW, device, profile_set, snr, build, loglik, key_scores, rank

rng = np.random.default_rng(2026)                    # fixed seed; the clone reveals each trace's mask
T, v, m = profile_set(20, rng, masked=True)
print("SNR on v,     samples 12-15:", " ".join(f"{x:.3f}" for x in snr(T, v)[12:16]))
print("SNR on v ^ m, samples 12-15:", " ".join(f"{x:.3f}" for x in snr(T, v ^ m)[12:16]))
print("SNR on m,     samples 12-15:", " ".join(f"{x:.3f}" for x in snr(T, m)[12:16]))
POI = [13, 14]
first, _, pooled1 = build(T[:, POI], v)              # first-order templates: one class per value of v
hw_means, hw_covs, _ = build(T[:, POI], HW[v], 9)    # second-order: a covariance per Hamming weight, no masks
mu1, mu2 = build(T[:, 13:14], v ^ m)[0][:, 0], build(T[:, 14:15], m)[0][:, 0]   # share templates
R = T[:, POI] - np.stack([mu1[v ^ m], mu2[m]], axis=1)
P = np.linalg.inv(R.T @ R / (len(T) - 512))          # pooled noise covariance of the two samples, inverted
IDX = np.arange(256)[:, None] ^ np.arange(256)       # IDX[v, m] = v ^ m


def mixture(X):
    """log f(x | v) = log of the average over all 256 masks of the Gaussian density (up to a constant)."""
    A, B = X[:, 0, None] - mu1, X[:, 1, None] - mu2  # deviations from every share mean
    out = np.empty((len(X), 256))
    for i in range(len(X)):
        D = P[0, 0] * A[i, IDX] ** 2 + 2 * P[0, 1] * A[i, IDX] * B[i] + P[1, 1] * B[i] ** 2
        q = -0.5 * D                                 # q[v, m] for share values v ^ m and m
        top = q.max(axis=1)
        out[i] = top + np.log(np.exp(q - top[:, None]).sum(axis=1))
    return out


KEY, RUNS, NA = 0x2B, 40, (100, 500, 1000, 2000, 5000)
att = np.random.default_rng(7)
r1, r2, r3 = (np.zeros((RUNS, len(NA))) for _ in range(3))
for r in range(RUNS):
    pts = att.integers(0, 256, NA[-1])
    X = device(pts, np.full(NA[-1], KEY), att, masked=True)[0][:, POI]
    L1, L2, L3 = loglik(X, first, pooled1), mixture(X), loglik(X, hw_means, hw_covs)
    r1[r] = [rank(key_scores(L1[:n], pts[:n]), KEY) for n in NA]
    r2[r] = [rank(key_scores(L2[:n], pts[:n]), KEY) for n in NA]
    r3[r] = [rank(key_scores(L3[:n], pts[:n], HW), KEY) for n in NA]
print("attack traces           ", " ".join(f"{n:6d}" for n in NA))
print("GE, first-order         ", " ".join(f"{g:6.1f}" for g in r1.mean(axis=0)))
print("GE, per-class covariance", " ".join(f"{g:6.1f}" for g in r3.mean(axis=0)))
print("GE, mixture over masks  ", " ".join(f"{g:6.1f}" for g in r2.mean(axis=0)))
print("SR, per-class covariance", " ".join(f"{s:6.2f}" for s in (r3 == 1).mean(axis=0)))
print("SR, mixture over masks  ", " ".join(f"{s:6.2f}" for s in (r2 == 1).mean(axis=0)))
```

</details>

```text id="masked-out" output-of="masked"
SNR on v,     samples 12-15: 0.048 0.053 0.057 0.058
SNR on v ^ m, samples 12-15: 0.063 0.552 0.057 0.054
SNR on m,     samples 12-15: 0.054 0.063 0.575 0.061
attack traces               100    500   1000   2000   5000
GE, first-order           135.2  148.4  138.8  133.1  133.7
GE, per-class covariance  103.2   46.1   19.1    5.0    1.2
GE, mixture over masks     84.1   34.5   10.2    1.4    1.0
SR, per-class covariance   0.07   0.10   0.20   0.50   0.90
SR, mixture over masks     0.00   0.17   0.30   0.78   1.00
```

Grouped by $v$, no sample rises above the estimation floor, so first-order POI selection finds nothing and the first-order attack stays near the rank of a blind guess, $(1 + 256)/2 = 128.5$, even with 5000 traces. An attacker who cannot learn the masks is not stopped either. Given $v$, the noise-free parts of samples 13 and 14 still move together more or less depending on $v$. A bit of $v$ that is 0 makes the matching bits of the two shares equal and a bit that is 1 makes them opposite, so with these weights their covariance gains $(8 - 2\,\mathrm{HW}(v))/16$ on top of the noise covariance. That depends only on the Hamming weight, so nine classes capture it. Templates with one covariance per class, profiled without any mask labels, pick this up as a [second-order attack](/differential-power-analysis#defences). In this device they need a few thousand traces: the average rank is 5.0 at 2000 traces and 1.2 at 5000.

Grouped by the shares, the same traces show SNRs of 0.552 and 0.575, so a copy that reveals its masks makes the attack cheaper. The mixture attack reaches an average rank of 1.4 at 2000 traces with a 78% success rate, against 50% for the second-order attack, while the unmasked device gave up its key in about 20 traces. Scoring also costs her 256 times more, one Gaussian per mask for every value.

Oswald and Mangard (CT-RSA 2007) studied template attacks on a masked AES implementation on an 8-bit microcontroller and concluded that, against an attacker who can profile this way, masking did not improve its security. Their best attack was a template-based DPA, and their other variants needed between about 30 and 1800 traces. How much masking helps against a profiled attacker therefore depends on the noise, a question the [masking chapters](/masking-in-software#second-order) take up, and on the masking order: first-order masking forces a second-order attack, which needs many more traces as the noise grows, and keeping the mask generator out of the attacker's control removes the cheaper mask-aware profiling. Locking [debug ports](/debug-ports-as-attack-surface) and test modes on production parts serves that goal. The defender pays for masking with fresh random bytes for every encryption, a masked S-box table of 256 entries rebuilt for every new mask, and extra cycles.

**Hiding and less contamination.** [Hiding countermeasures](/hiding-countermeasures) such as shuffling the order of the 16 S-box lookups and inserting random delays move the leak in time, so a fixed POI holds the target byte only part of the time and the templates see a mixture. Chari and his co-authors stated the underlying design rule: use sensitive values in the clear as little as possible, for example by moving keys over dedicated hardware paths instead of through registers and buses shared with other data.

**How defences are evaluated.** A [leakage assessment](/leakage-assessment-tvla) first shows whether and where a device leaks. Because a template attack is the worst case for a given set of traces, evaluators then run profiled attacks with every advantage they can give themselves, including known masks on a test copy, and report the guessing entropy against the number of attack traces. Choudary and Kuhn noted that template-attack evaluations are often a requirement for Common Criteria certification.

<Quiz id="q8" />

## A last exercise {#exercise}

An evaluator profiles a byte that takes 256 values on 8 points of interest.

1. How many distinct numbers are in one covariance matrix, and how many in total with one covariance per value?
2. She can record only 6 profiling traces per value. Can she use per-value covariances? Can she use a pooled one?
3. Two values of the byte have template means at Mahalanobis distance $\Delta = 4$ under the pooled covariance. How often does one trace confuse them?

> [!SOLUTION] Show solution
> 1. A symmetric $8 \times 8$ matrix has $8 \cdot 9 / 2 = 36$ distinct entries, so per-value covariances hold $256 \times 36 = 9216$ numbers.
> 2. A covariance over $m = 8$ samples is singular unless it comes from more than 8 traces, so 6 traces per value cannot give invertible per-value covariances. The pooled covariance is estimated from all $256 \times 6 = 1536$ traces with $1536 - 256 = 1280$ degrees of freedom, far more than the 8 it needs.
> 3. With equal priors the error probability is
>
>    $$
>    P = \tfrac12\,\mathrm{erfc}\!\left(\frac{4}{2\sqrt2}\right) = 0.0228 ,
>    $$
>
>    about 2 traces in 100. This is the normal tail beyond $\Delta/2 = 2$ standard deviations: the decision boundary lies half-way between the two means.

The next chapter, [machine-learning profiled attacks](/machine-learning-profiled-attacks), keeps the two phases and replaces the Gaussian templates by classifiers trained on the profiling traces, which do not assume Gaussian noise and can cope with misaligned traces.

## Sources {#sources}

- Chari, Rao and Rohatgi, "Template Attacks", Cryptographic Hardware and Embedded Systems (CHES 2002), LNCS 2523, Springer, 2003.
- Choudary and Kuhn, "Efficient Template Attacks", Smart Card Research and Advanced Applications (CARDIS 2013), LNCS 8419, Springer, 2014.
- Choudary and Kuhn, "Efficient, Portable Template Attacks", IEEE Transactions on Information Forensics and Security, 2018.
- Archambeau, Peeters, Standaert and Quisquater, "Template Attacks in Principal Subspaces", CHES 2006, LNCS 4249, Springer.
- Schindler, Lemke and Paar, "A Stochastic Model for Differential Side Channel Cryptanalysis", CHES 2005, LNCS 3659, Springer.
- Gierlichs, Lemke-Rust and Paar, "Templates vs. Stochastic Methods", CHES 2006, LNCS 4249, Springer.
- Oswald and Mangard, "Template Attacks on Masking: Resistance Is Futile", Topics in Cryptology (CT-RSA 2007), LNCS 4377, Springer.
- Mangard, Oswald and Popp, *Power Analysis Attacks: Revealing the Secrets of Smart Cards*, Springer, 2007 (template attacks, in the chapter on simple power analysis).
