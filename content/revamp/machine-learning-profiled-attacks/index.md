---
title: "Profiled Attacks With Machine Learning: Classifiers, ASCAD and How to Evaluate Them"
slug: "machine-learning-profiled-attacks"
date: "2026-12-24"
updated: "2026-12-24"
description: "A profiled side-channel attack is a classification problem: train a classifier on labelled traces from a copy of the device, then turn its class probabilities into a ranking of key guesses. This chapter does that with scikit-learn on simulated traces, shows why accuracy is the wrong yardstick, and compares classifiers with templates on aligned, misaligned and masked traces."
tags: [hardware-security, side-channels, power-analysis, profiled-attacks, machine-learning, deep-learning, guessing-entropy, ascad]
series: "hardware-security"
series_order: 114
teaches: [hws-ml-profiled-attack, hws-ml-sca-metrics, hws-ml-vs-templates]
mentions: [hws-template-attack, hws-guessing-entropy, sklearn-fit-predict]
prerequisites: [template-and-profiled-attacks]
merged_from: []
---

A [template attack](/template-and-profiled-attacks) learns, on a copy of the target device, what the traces look like for each value of an intermediate, and models each value's traces as a multivariate Gaussian. Seen from machine learning, this is a classifier: the training data are labelled traces, and the trained model returns, for a new trace, a probability for each class. Any other classifier that returns probabilities can take the template's place, and it does not need the Gaussian assumption, the choice of points of interest, or traces that line up in time.

Researchers tried support vector machines on power traces in 2011 (Hospodar and co-authors), and Lerman, Bontempi and Markowitch compared several machine-learning classifiers with templates soon after. Maghrebi, Portigliatti and Prouff applied deep neural networks in 2016 and reported that they matched or beat templates on unprotected and masked AES. Since then deep learning has become a common tool in side-channel research and evaluation, and the field has had to learn how to judge such attacks, because the usual machine-learning scores give misleading answers here.

This chapter builds a profiled attack with scikit-learn, converts class probabilities into a ranking of key guesses, shows why accuracy misleads, and compares classifiers with templates on aligned traces, on misaligned traces and on a masked implementation. All traces are simulated from a small leakage model with a fixed random seed, and no real device is measured.

**Prerequisites:** [Template attacks](/template-and-profiled-attacks) for the [profiling and attack phases](/template-and-profiled-attacks#phases), [points of interest](/template-and-profiled-attacks#poi) and the [pooled covariance](/template-and-profiled-attacks#pooled); [guessing entropy](/success-rate-key-rank-and-trace-counts#guessing-entropy) for the average rank of the key; and scikit-learn's [`fit` and `predict`](/getting-started-with-python-for-machine-learning-a-beginners-guide) interface.

## Profiling as a classification problem {#classification}

**The threat model.** The attacker has a profiling device of the same model as the target, on which she can choose the key and the plaintexts and record as many traces as she likes. On the target she can record traces of encryptions with known plaintexts under the unknown key. This is the [template attacker](/template-and-profiled-attacks#threat-model) of the previous chapter, and it is also the evaluator of a certification lab, who profiles an open sample of a product to estimate what the strongest attacker could do.

**The data.** Each profiling trace is a vector $t$ of samples, and its label is a value computed from the known plaintext byte $p$ and key byte $k$. The usual target is the first-round S-box output $v = S(p \oplus k)$. Two labellings are common.

- **Identity labels**, $z = v$, give 256 classes, one per byte value. With random plaintexts and keys every class is equally likely.
- **Hamming-weight labels**, $z = \mathrm{HW}(v)$, give 9 classes. The class sizes follow the binomial coefficients: among the 256 byte values, 1, 8, 28, 56, 70, 56, 28, 8 and 1 have weight 0 to 8. The classes are therefore very unequal, and class 4 alone holds 70 of the 256 values.

A classifier trained on these pairs learns a function from a trace to a probability vector $\Pr[z \mid t]$. In scikit-learn this is `fit(t, z)` on the profiling traces and `predict_proba(t)` on the attack traces. Figure 1 shows the two phases.

![Two columns. Left, the profiling phase on the attacker's own copy: a profiling device whose key is known and set freely gives labelled traces (t, z) with z = S(p XOR k), which train a classifier. Right, the attack phase: the target device with an unknown key gives attack traces with known plaintexts, and the trained classifier turns each trace into probabilities Pr[z given t]. Below, every key guess g is scored by summing log Pr[S(p XOR g) given t] over the traces, and the guesses are ranked; the rank of the true key gives the guessing entropy.](figures/pipeline.svg)

*Figure 1. A profiled attack with a classifier. Only the classifier differs from a template attack.*

**The simulated device.** Every trace in this chapter has 20 samples of Gaussian noise with standard deviation $\sigma = 1$. Two samples also carry data. Sample 4 adds $\mathrm{HW}(v)$, and sample 11 adds a weighted sum of the bits of $v$ with weights 1.4, 0.6, 1.1, 0.8, 1.3, 0.7, 0.9 and 1.2. Real devices do not leak every bit equally, and the unequal weights mean that the trace says more about $v$ than its Hamming weight alone. The signal-to-noise ratio of each leaking sample is the variance of its data term over the noise variance: $2/1 = 2$ at sample 4, since the weight of a random byte has variance 2, and $\sum_b w_b^2 / 4 = 2.15$ at sample 11. Every other sample has SNR 0.

The attacker profiles on 20,000 traces with random keys, about 78 per class for identity labels, and attacks with traces under the key byte `0x2b`. The classifier is not told which samples leak.

## From class probabilities to a key ranking {#key-ranking}

A classifier answers a question about one trace: which value of $v$ produced it? The attacker wants something else, the key, and she has many traces. The bridge is the known plaintext. For a key guess $g$, attack trace $i$ with plaintext $p_i$ should belong to the class $z_i(g) = S(p_i \oplus g)$. A good guess is one whose predicted classes the classifier finds likely, trace after trace.

**The rule.** The traces are independent given the key, so by Bayes' rule the probability of guess $g$ after $N$ traces is proportional to a product over traces:

$$
\begin{aligned}
\Pr[g \mid t_1, \dots, t_N]
&\propto \prod_{i=1}^{N} \Pr[t_i \mid z_i(g)] \\
&= \prod_{i=1}^{N} \frac{\Pr[z_i(g) \mid t_i]\,\Pr[t_i]}{\Pr[z_i(g)]} .
\end{aligned}
$$

The factors $\Pr[t_i]$ are the same for every guess. With identity labels every class has prior $1/256$, so the denominators are the same for every guess too. Taking logarithms turns the product into a sum, and the score of guess $g$ is

$$
d_N(g) = \sum_{i=1}^{N} \log \Pr[z_i(g) \mid t_i] .
$$

It has the form of the [template score](/template-and-profiled-attacks#scoring), with the classifier's class probabilities in place of the Gaussian likelihoods.

The attacker sorts the 256 guesses by $d_N(g)$, and the evaluator, who knows the key, records its rank. With Hamming-weight labels the priors differ from guess to guess, so each term must be divided by $\Pr[z_i(g)]$. The [last exercise](#exercise) shows what goes wrong if it is not.

**A toy example.** Take a 2-bit cipher with the S-box $S = [2, 0, 3, 1]$, so $S(0) = 2$, $S(1) = 0$, $S(2) = 3$ and $S(3) = 1$, and the unknown key $k = 1$. The attacker records two traces, with plaintexts 0 and 3, and the classifier returns the bars in Figure 2. For guess $g$, trace 1 should be in class $S(0 \oplus g)$ and trace 2 in class $S(3 \oplus g)$. The table lists these predicted classes, for trace 1 and trace 2, and the product of their probabilities:

| $g$ | Classes | Score |
|---|---|---|
| 0 | 2, 1 | $0.4 \times 0.1 = 0.04$ |
| 1 | 0, 3 | $0.3 \times 0.35 = 0.105$ |
| 2 | 3, 0 | $0.2 \times 0.1 = 0.02$ |
| 3 | 1, 2 | $0.1 \times 0.45 = 0.045$ |

![Top: the classifier output for two traces as four bars each, one per class z from 0 to 3. Trace 1 (plaintext 0) gives 0.3, 0.1, 0.4 and 0.2; its true class 0 is red and the tallest bar is class 2. Trace 2 (plaintext 3) gives 0.1, 0.1, 0.45 and 0.35; its true class 3 is red and the tallest bar is class 2. Bottom: the score of each key guess is the product of the probabilities of the classes it predicts: 0.04, 0.105, 0.02 and 0.045 for guesses 0 to 3. The true key 1 scores highest.](figures/key-scores.svg)

*Figure 2. Scoring key guesses on a toy cipher. The classifier's top class is wrong on both traces, and the true key still wins.*

The classifier picked the wrong class for both traces, since class 2 has the tallest bar each time, yet the true key ranks first. Its predicted classes received fairly high probability on both traces, while every wrong guess drew one low probability. This is the central point of the chapter: the attack uses the whole probability vector of every trace, and the top class of a single trace matters little.

Two details matter in code. Logarithms keep the score from underflowing, since a product of thousands of probabilities near $1/256$ is far below the smallest double. And a probability of exactly 0 would give $\log 0 = -\infty$, so one overconfident mistake would rule out the true key forever. The helper `key_scores` in the module shown after the program therefore replaces probabilities under $10^{-40}$ by $10^{-40}$. For each trace it builds the class that each of the 256 guesses predicts, picks those 256 probabilities out of the classifier's row with `take_along_axis`, and returns their logarithms. The program below trains multinomial logistic regression on the 20,000 profiling traces and attacks with the first traces of the target.

```python title="first_attack.py"
import numpy as np
from sklearn.linear_model import LogisticRegression
from sim import device, key_scores

KEY = 0x2B                                   # the target's key byte, unknown to the attacker
rng = np.random.default_rng(0)               # seed 0: the same traces on every run
tp, pp, vp = device(20000, rng)              # profiling: random keys, labels v = S(p ^ k)
ta, pa, va = device(5000, rng, key=KEY)      # attack: the target's fixed key
clf = LogisticRegression(max_iter=1000).fit(tp, vp)
proba = clf.predict_proba(ta)                # Pr[v | t] for every attack trace: 256 columns
acc = (proba.argmax(axis=1) == va).mean()
print(f"accuracy on attack traces {acc:.4f}, chance {1 / 256:.4f}")
total = np.cumsum(key_scores(proba, pa), axis=0)     # running sums of log Pr, one column per guess
for n in (1, 2, 5, 10, 20, 50):
    s = total[n - 1]
    rank = 1 + (s > s[KEY]).sum()
    print(f"after {n:2d} traces: best guess 0x{s.argmax():02x}, rank of 0x2b {rank}")
```

```text id="first-out" output-of="first_attack"
accuracy on attack traces 0.0238, chance 0.0039
after  1 traces: best guess 0x3b, rank of 0x2b 99
after  2 traces: best guess 0x45, rank of 0x2b 16
after  5 traces: best guess 0xce, rank of 0x2b 3
after 10 traces: best guess 0x2b, rank of 0x2b 1
after 20 traces: best guess 0x2b, rank of 0x2b 1
after 50 traces: best guess 0x2b, rank of 0x2b 1
```

<details><summary>Full program</summary>

```python title="sim.py" id="sim-full"
"""A simulated toy device, its SNR, and key ranking from a classifier's class probabilities (numpy only)."""
import numpy as np
from threadpoolctl import threadpool_limits

threadpool_limits(1)                                    # one BLAS thread: identical results on every run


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
assert SBOX[0x00] == 0x63 and SBOX[0x53] == 0xED       # two entries of the FIPS 197 table
BITS = (np.arange(256)[:, None] >> np.arange(8)) & 1    # BITS[v, b]: bit b of v
W = np.array([1.4, 0.6, 1.1, 0.8, 1.3, 0.7, 0.9, 1.2])  # unequal bit weights at the second leak
L, A, B = 20, 4, 11                                     # samples per trace, the two leaking samples
NS = [1, 2, 3, 5, 7, 10, 15, 20, 30, 50, 70, 100, 150, 200, 300, 500, 700, 1000]


def device(n, rng, key=None, sigma=1.0, masked=False, desync=0):
    """n traces of L samples. key=None draws a random key per trace (profiling).
    Unmasked: sample A leaks HW(v), sample B leaks W . bits(v), with v = S(p ^ k).
    Masked: sample A leaks HW(v ^ m), sample B leaks HW(m), with a fresh random mask m.
    desync: the whole leaking event starts 0..desync samples late (uniform)."""
    p = rng.integers(0, 256, n)
    k = rng.integers(0, 256, n) if key is None else np.full(n, key)
    v = SBOX[p ^ k]
    t = rng.normal(0.0, sigma, (n, L))
    s = rng.integers(0, desync + 1, n)
    rows = np.arange(n)
    if masked:
        m = rng.integers(0, 256, n)
        t[rows, A + s] += HW[v ^ m]
        t[rows, B + s] += HW[m]
    else:
        t[rows, A + s] += HW[v]
        t[rows, B + s] += BITS[v] @ W
    return t, p, v


def snr(t, z, classes=256):
    """Per sample: variance of the class means over the mean of the class variances."""
    mu = np.array([t[z == c].mean(axis=0) for c in range(classes)])
    var = np.array([t[z == c].var(axis=0) for c in range(classes)])
    return mu.var(axis=0) / var.mean(axis=0)


def key_scores(proba, p, label=None, prior=None):
    """Per trace and key guess g: log Pr[label(S(p ^ g)) | t], divided by the label's prior if given."""
    z = SBOX[p[:, None] ^ np.arange(256)[None, :]]
    if label is not None:
        z = label[z]
    s = np.log(np.maximum(np.take_along_axis(proba, z, axis=1), 1e-40))
    return s if prior is None else s - np.log(prior[z])


def guessing_entropy(scores, key, ns, rng, R=100):
    """Mean rank of the true key over R random orderings of the attack traces, after n traces for n in ns.
    Ties count half: a guess with the same score as the key is placed above it in half of the orderings."""
    ranks = np.zeros(len(ns))
    for _ in range(R):
        cum = np.cumsum(scores[rng.permutation(len(scores))[:max(ns)]], axis=0)
        for i, n in enumerate(ns):
            c = cum[n - 1]
            ranks[i] += 1 + (c > c[key]).sum() + ((c == c[key]).sum() - 1) / 2
    return ranks / R
```

</details>

The classifier picks the right value of $v$ for only 2.38% of the attack traces, about six times the chance level of $1/256$, and that is enough to find the key within a few traces. After one trace the key is at rank 99, after two at rank 16, after five at rank 3, and from ten traces on it is first. Each trace adds a little evidence, and the evidence for the true key adds up while the wrong guesses' scores drift at random.

<Quiz id="q1" />

## Accuracy, perceived information and guessing entropy {#metrics}

A machine-learning practitioner judges a classifier by its accuracy on held-out data, the fraction of traces whose top class is the true class. Picek, Heuser, Jovic, Bhasin and Regazzoni showed in 2019 (IACR Transactions on Cryptographic Hardware and Embedded Systems) that accuracy can be badly misleading for side-channel attacks, for two reasons.

1. **Accuracy looks at one trace and one class.** The key ranking combines the whole probability vector of many traces. A classifier can be right on few traces and still give the true class a little more probability than average on most of them, as the logistic model above does.
2. **Imbalanced labels reward the majority class.** With Hamming-weight labels, a model that always answers "weight 4" is right on $70/256 \approx 27.3\%$ of the traces and has learned nothing about the device.

The program below trains three classifiers on the same 20,000 traces: scikit-learn's `DummyClassifier`, which predicts the most frequent Hamming weight and returns the class frequencies as its probabilities, and logistic regression on Hamming-weight and on identity labels. For each it prints the accuracy on the attack traces, the perceived information defined below, and the guessing entropy after 1, 5, 10, 20 and 50 traces. The guessing entropy is averaged over 100 random orderings of the 5,000 attack traces, and each guess whose score ties the key's counts as half a place above it.

```python title="metrics.py"
import numpy as np
from sklearn.dummy import DummyClassifier
from sklearn.linear_model import LogisticRegression
from sim import device, key_scores, guessing_entropy, HW, NS

KEY, ID = 0x2B, np.arange(256)                       # ID: the identity labelling z = v
rng = np.random.default_rng(0)
tp, pp, vp = device(20000, rng)
ta, pa, va = device(5000, rng, key=KEY)
models = {"HW, majority": (DummyClassifier(), HW),
          "HW, logistic": (LogisticRegression(max_iter=1000), HW),
          "identity, logistic": (LogisticRegression(max_iter=1000), ID)}
GE, ACC = {}, {}
for name, (clf, label) in models.items():
    zp, za = label[vp], label[va]
    prior = np.bincount(zp) / len(zp)                # Pr[z] estimated from the profiling labels
    proba = clf.fit(tp, zp).predict_proba(ta)
    ACC[name] = acc = (proba.argmax(axis=1) == za).mean()
    pi = -(prior * np.log2(prior)).sum() + np.log2(proba[np.arange(len(za)), za]).mean()
    GE[name] = guessing_entropy(key_scores(proba, pa, label, prior), KEY, NS, np.random.default_rng(1))
    ge = " ".join(f"{GE[name][NS.index(n)]:6.2f}" for n in (1, 5, 10, 20, 50))
    print(f"{name:18s} acc {acc:.3f}  PI {pi:5.2f} bits  GE {ge}")
```

```text id="metrics-out" output-of="metrics"
HW, majority       acc 0.272  PI  0.00 bits  GE 128.50 128.50 128.50 128.50 128.50
HW, logistic       acc 0.559  PI  1.14 bits  GE  57.81   4.10   1.08   1.00   1.00
identity, logistic acc 0.024  PI  1.04 bits  GE  49.69   3.69   1.15   1.00   1.00
```

The majority classifier has an accuracy of 0.272, more than ten times that of the identity model, and its guessing entropy stays at 128.5 for every $N$: its probabilities are the class frequencies whatever the trace, so after dividing by the prior every guess gets the same score, and the key's rank is a fair draw from 1 to 256. The Hamming-weight logistic model is 23 times as accurate as the identity model, 0.559 against 0.024, yet the two find the key after about the same number of traces, and the identity model is slightly ahead after 5 traces. Accuracy ranks these three models in an order that has little to do with how well they attack. Figure 3 shows the curves.

![Guessing entropy against the number of attack traces from 1 to 1000, both axes logarithmic, for three classifiers. The majority classifier on Hamming-weight labels, accuracy 0.272, is a flat dashed line at 128.5. Logistic regression on Hamming-weight labels, accuracy 0.559, and on identity labels, accuracy 0.024, both fall from about 50 at one trace to 1 by 20 traces, almost on top of each other.](figures/acc-ge.svg)

*Figure 3. Guessing entropy of three classifiers with very different accuracies. The majority classifier never recovers the key.*

**The side-channel metrics.** An evaluation reports what the attacker cares about. The [guessing entropy](/success-rate-key-rank-and-trace-counts#guessing-entropy) $\mathrm{GE}(N)$ is the average rank of the true key after $N$ traces, estimated over many independent attack sets or random orderings of a large one, and the [success rate](/success-rate-key-rank-and-trace-counts#success-rate) is the fraction of attacks that put the key first. Papers on deep-learning attacks often summarise a curve by $N_{\mathrm{GE}=1}$, the smallest number of traces after which the guessing entropy is 1. For the identity model here the guessing entropy is 1.15 after 10 traces and 1.00, to two decimals, after 20.

**Perceived information.** One number can be computed on held-out traces without running any attack. If the true class of trace $i$ is $z_i$, the perceived information of a model $\hat{q}$ is

$$
\mathrm{PI} = H(Z) + \frac{1}{n} \sum_{i=1}^{n} \log_2 \hat{q}(z_i \mid t_i) ,
$$

the entropy of the label minus the model's average cross-entropy on the traces, in bits. A model that returns the prior has a perceived information of 0, as the majority classifier shows, and a model that is confidently wrong has a negative one. The two logistic models have about the same perceived information, 1.14 and 1.04 bits, which agrees with their guessing entropies. Masure, Dumas and Prouff proved in 2020 (IACR Transactions on Cryptographic Hardware and Embedded Systems) that training a network by minimising the usual cross-entropy loss is asymptotically the same as maximising the perceived information, a lower bound on the mutual information between the leakage and the label that Renauld and co-authors introduced in 2011. The cross-entropy on a validation set therefore measures the same quantity that the key ranking uses.

**What a sound evaluation reports.**

- The guessing entropy or success rate against $N$, from many random attack sets taken from traces the classifier never saw in training.
- The number of profiling traces, how a validation set was split off, and how many hyperparameter settings were tried.
- The perceived information or validation loss, as a check that the model learned something before any attack is run.
- For imbalanced labels, the prior correction in the key scores. Picek and co-authors also showed that balancing the training set, for example with the oversampling method SMOTE, can help a model that otherwise collapses onto the majority class.

> [!DEEPER] Going deeper
> **Why the key ranking forgives a low accuracy.** For identity labels, the expected gap per trace between the true key's score and a wrong guess's score is $\mathbb{E}[\ln \hat{q}(z \mid t) - \ln \hat{q}(z' \mid t)]$, where $z'$ is the class the wrong guess predicts. The S-box maps a wrong guess to an essentially unrelated class, so $z'$ behaves like a uniformly random class, and $-\mathbb{E}[\ln \hat{q}(z' \mid t)]$ is the cross-entropy of the uniform distribution against $\hat{q}$, which is at least $\ln 256$. The expected gap is therefore at least $\ln 256 + \mathbb{E}[\ln \hat{q}(z \mid t)] = \mathrm{PI} \cdot \ln 2$ nats. A positive perceived information therefore means that the true key pulls ahead on average, however rarely its class is the top one. Accuracy only counts whether $z$ beats all 255 other classes on a single trace.
>
> **Other labellings.** Some attacks label each bit of $v$ separately and combine eight binary classifiers. Others target the Hamming distance between a register's old and new value. The scoring rule is always the same: map each key guess to the label it predicts for each trace, add the log probabilities, and divide by the label's prior when the labels are not uniform.

<Quiz id="q2" />

## Templates and classifiers side by side {#ml-vs-templates}

A template attack and logistic regression look different in code, but they produce the same kind of model. A template is a **generative** classifier: it estimates how traces of each class are distributed, $\Pr[t \mid z]$, and turns that into $\Pr[z \mid t]$ by Bayes' rule. Logistic regression is **discriminative**: it fits $\Pr[z \mid t]$ directly. In scikit-learn, a template with a pooled covariance is `LinearDiscriminantAnalysis` and a template with one covariance per class is `QuadraticDiscriminantAnalysis`.

**A pooled template is a linear classifier.** With mean $\mu_z$ for class $z$ and a covariance $\Sigma$ [shared by all classes](/template-and-profiled-attacks#pooled), the log density of a trace is

$$
\begin{aligned}
\log \Pr[t \mid z]
&= -\tfrac{1}{2}(t - \mu_z)^{\top} \Sigma^{-1} (t - \mu_z) + c \\
&= \mu_z^{\top} \Sigma^{-1} t - \tfrac{1}{2} \mu_z^{\top} \Sigma^{-1} \mu_z \\
&\quad - \tfrac{1}{2} t^{\top} \Sigma^{-1} t + c ,
\end{aligned}
$$

where $c$ does not depend on $z$. The last line is the same for every class, so it cancels when the probabilities are normalised over $z$. What remains is

$$
\begin{aligned}
\Pr[z \mid t] &= \frac{e^{a_z(t)}}{\sum_{z'} e^{a_{z'}(t)}}, \\
a_z(t) &= w_z^{\top} t + b_z ,
\end{aligned}
$$

with $w_z = \Sigma^{-1} \mu_z$ and $b_z = -\tfrac{1}{2} \mu_z^{\top} \Sigma^{-1} \mu_z + \log \Pr[z]$. This is exactly the form of [softmax regression](/logistic-regression-and-linear-classifiers#softmax), which is what scikit-learn's `LogisticRegression` fits for more than two classes. The two methods choose $w_z$ and $b_z$ differently. The template computes them from estimated means and one covariance, which is efficient when the noise really is Gaussian with a shared covariance. Logistic regression fits them by maximising the likelihood of the labels, which makes no assumption about the noise but has more free parameters to estimate.

**Parameter counts.** A pooled template on the two leaking samples has $256 \times 2 = 512$ means and 3 covariance entries, 515 numbers in all. Logistic regression on all 20 samples has $256 \times (20 + 1) = 5376$ weights and biases. A [multilayer perceptron](/neural-nets-the-talk-of-the-town#sklearn) with two hidden layers of 64 units has $20 \cdot 64 + 64 = 1344$ parameters in the first layer, $64 \cdot 64 + 64 = 4160$ in the second and $64 \cdot 256 + 256 = 16{,}640$ in the output layer, 22,144 in all.

The program below compares the three on the same 20,000 profiling traces. The template uses the two samples with the highest SNR, chosen from the profiling traces as in the [template chapter](/template-and-profiled-attacks#poi); the two classifiers see all 20 samples. It runs twice, once on aligned traces and once on traces whose leaking samples are shifted by a random 0 to 4 positions, which the [next section](#desync) discusses.

```python title="compare.py"
import numpy as np
from sklearn.discriminant_analysis import LinearDiscriminantAnalysis as LDA
from sklearn.linear_model import LogisticRegression
from sklearn.neural_network import MLPClassifier
from sim import device, snr, key_scores, guessing_entropy, NS

KEY, SHOW = 0x2B, (1, 5, 10, 20, 50, 100, 500)
GE = {}
for desync in (0, 4):
    rng = np.random.default_rng(0)
    tp, pp, vp = device(20000, rng, desync=desync)
    ta, pa, va = device(5000, rng, key=KEY, desync=desync)
    pois = sorted(np.argsort(snr(tp, vp))[-2:])              # the two samples with the highest SNR
    models = {"template": (LDA(priors=np.full(256, 1 / 256)), pois),
              "logistic": (LogisticRegression(max_iter=1000), slice(None)),
              "MLP": (MLPClassifier((64, 64), early_stopping=True, random_state=0), slice(None))}
    print(f"desync {desync}: POIs {pois[0]} and {pois[1]}")
    print(f"desync {desync}, GE after N =" + "".join(f"{n:7d}" for n in SHOW))
    for name, (clf, cols) in models.items():
        proba = clf.fit(tp[:, cols], vp).predict_proba(ta[:, cols])
        GE[desync, name] = g = guessing_entropy(key_scores(proba, pa), KEY, NS, np.random.default_rng(1))
        print(f"  {name:21s}" + "".join(f"{g[NS.index(n)]:7.2f}" for n in SHOW))
```

```text id="compare-out" output-of="compare"
desync 0: POIs 4 and 11
desync 0, GE after N =      1      5     10     20     50    100    500
  template               47.40   3.05   1.07   1.00   1.00   1.00   1.00
  logistic               50.51   3.73   1.14   1.00   1.00   1.00   1.00
  MLP                    50.06   3.76   1.16   1.00   1.00   1.00   1.00
desync 4: POIs 5 and 14
desync 4, GE after N =      1      5     10     20     50    100    500
  template              120.46 100.19 101.05  90.77  54.90  40.93   2.85
  logistic               75.73  36.59  18.88   5.12   1.08   1.00   1.00
  MLP                    63.38   6.61   1.58   1.00   1.00   1.00   1.00
```

On aligned traces the SNR finds samples 4 and 11, the template is slightly ahead at every small $N$ (47.40 against about 50 after one trace, 3.05 against about 3.7 after five), and all three reach rank 1 by 20 traces. This is what theory predicts. The simulated noise is Gaussian with the same covariance for every class, so the pooled template is the correct model of the device, and with the correct model the Bayes classifier is the best possible. A classifier with more parameters can approach it, given enough data, but cannot beat it. The top panel of Figure 4 shows the three curves nearly on top of each other.

![Two panels of guessing entropy against the number of attack traces, both axes logarithmic. Top, aligned traces: the template, logistic regression and the MLP almost coincide and reach 1 by about 20 traces. Bottom, traces shifted by up to 4 samples: the MLP reaches 1 first, at about 20 traces, logistic regression next, at about 50, and the template on two fixed samples is still at about 41 after 100 traces.](figures/ge-compare.svg)

*Figure 4. A pooled template, logistic regression and an MLP on aligned and on shifted traces.*

**When each one wins.** Templates win when their assumptions hold: Gaussian noise, known points of interest and aligned traces. They need far fewer profiling traces, because they estimate few parameters, and they have no hyperparameters to tune. Classifiers win when the assumptions fail: when the leak is spread over many samples, when the traces are misaligned, or when only a combination of samples depends on the key, as under masking. Deep networks also take raw traces of hundreds or thousands of samples, so the evaluator can skip the selection of points of interest. The price is more profiling data, training time, hyperparameter search and the risk of overfitting.

<Quiz id="q3" />

## Misaligned traces {#desync}

In a real measurement the operation of interest does not always occur at the same sample. The trigger has jitter, the clock may be deliberately unstable, and [random delays](/hiding-countermeasures#random-delays) insert a random number of dummy instructions before it. The simulation models this by starting the whole leaking event 0 to 4 samples late, with each shift equally likely.

The lower half of the output above shows the effect. The SNR is now spread over samples 4 to 8 and 11 to 15, and its two highest values fall on samples 5 and 14. The template looks only at those two samples. Sample 5 holds the first leak only when the shift is 1, and sample 14 holds the second only when the shift is 3, so each catches its leak in one trace out of five and no trace has both. On most traces the template sees only noise. Its guessing entropy is still 40.93 after 100 traces and 2.85 after 500. Logistic regression sees all 20 samples and can spread its weights over the five possible positions; its guessing entropy is 1.08 after 50 traces. The MLP reaches rank 1 at about 20 traces, close to its aligned result, because its hidden units can respond to the leak wherever it falls.

**Convolutional networks.** Cagli, Dumas and Prouff showed in 2017 (CHES) that a convolutional neural network trained on misaligned traces attacks them without the realignment and point selection that a template needs. A [convolution](/cnns-the-eyes-of-ml#sharing) applies the same small filter at every position of the trace, so a pattern is detected wherever it occurs, and [pooling layers](/cnns-the-eyes-of-ml#pooling) then discard part of the information about where it occurred. They also trained on copies of the profiling traces shifted at random, a form of data augmentation, so that the network learns that shifts do not change the label, and they reported good results against several kinds of misalignment, including the clock jitter of a protected hardware implementation.

**The classical answer** is to [realign the traces](/power-measurement-setups#static-alignment) before building templates, for example by shifting each trace to maximise its correlation with a reference pattern. This works for a constant shift per trace. It works poorly when random delays occur between operations, because a different shift is needed for each part of the trace. The [hiding chapter](/hiding-countermeasures#random-delays) quantifies how much random delays raise the number of traces for non-profiled attacks.

<Quiz id="q4" />

## Masking against classifiers {#masking}

[Boolean masking](/masking-in-software#shares) splits the S-box output into two shares, $v \oplus m$ and $m$, with a fresh random mask $m$ for every encryption, and computes on the shares only. In the simulated masked device, sample 4 leaks $\mathrm{HW}(v \oplus m)$ and sample 11 leaks $\mathrm{HW}(m)$. For any fixed $v$, the share $v \oplus m$ is a uniformly random byte, so each sample on its own has the same distribution for every $v$, and its SNR is zero.

**What still depends on $v$** is how the two samples vary together. Write $x_b$ for bit $b$ of $v \oplus m$ and $m_b$ for bit $b$ of $m$. If bit $b$ of $v$ is 0, then $x_b = m_b$ and the covariance of $x_b$ and $m_b$ is $+1/4$; if it is 1, then $x_b = 1 - m_b$ and the covariance is $-1/4$. Bits in different positions are independent, so for $h = \mathrm{HW}(v)$,

$$
\begin{aligned}
\mathrm{Cov}\bigl(\mathrm{HW}(v \oplus m), \mathrm{HW}(m)\bigr)
&= \frac{8 - h}{4} - \frac{h}{4} \\
&= \frac{4 - h}{2} .
\end{aligned}
$$

The class means are equal, and only the covariance between the two samples carries the secret. Every model that depends only on class means therefore fails. That includes a pooled template and, by the derivation above, logistic regression, whose log probabilities are linear in the samples. A model that can form products of samples, or more general nonlinear functions, can still succeed: a template with one covariance matrix per class, or a neural network with a nonlinear hidden layer.

The program below profiles with 50,000 masked traces, uses Hamming-weight labels with the prior correction, and lowers the noise to $\sigma = 0.5$ so that the attack finishes in a few hundred traces. None of the models is shown the masks. The template with one covariance per class is told which two samples hold the shares, knowledge that the SNR cannot provide here.

```python title="masked.py"
import numpy as np
from sklearn.discriminant_analysis import QuadraticDiscriminantAnalysis as QDA
from sklearn.linear_model import LogisticRegression
from sklearn.neural_network import MLPClassifier
from sim import device, snr, key_scores, guessing_entropy, HW, NS

KEY, SHOW = 0x2B, (1, 10, 50, 100, 200, 500, 1000)
rng = np.random.default_rng(0)
tp, pp, vp = device(50000, rng, sigma=0.5, masked=True)      # each trace has a fresh mask
ta, pa, va = device(10000, rng, key=KEY, sigma=0.5, masked=True)
zp = HW[vp]                                                  # Hamming-weight labels, 9 classes
print(f"largest SNR of HW(v) over the 20 samples: {snr(tp, zp, 9).max():.4f}")
prior = np.bincount(zp) / len(zp)
models = {"logistic": (LogisticRegression(max_iter=1000), slice(None)),
          "MLP": (MLPClassifier((64, 64), early_stopping=True, random_state=0), slice(None)),
          "QDA template": (QDA(), [4, 11])}                  # told where the two shares leak
print("GE after N =" + " " * 10 + "".join(f"{n:7d}" for n in SHOW))
GE = {}
for name, (clf, cols) in models.items():
    proba = clf.fit(tp[:, cols], zp).predict_proba(ta[:, cols])
    GE[name] = g = guessing_entropy(key_scores(proba, pa, HW, prior), KEY, NS, np.random.default_rng(1))
    print(f"  {name:20s}" + "".join(f"{g[NS.index(n)]:7.2f}" for n in SHOW))
```

```text id="masked-out" output-of="masked"
largest SNR of HW(v) over the 20 samples: 0.0028
GE after N =                1     10     50    100    200    500   1000
  logistic             141.96 131.36 135.13 139.25 137.08 151.60 166.70
  MLP                  117.03  67.04  13.84   3.25   1.13   1.00   1.00
  QDA template         126.93  62.55   8.97   1.83   1.02   1.00   1.00
```

The largest SNR over the 20 samples is 0.0028, a value that estimation noise alone can produce: the two rarest classes, weights 0 and 8, hold only about 195 profiling traces each. Logistic regression never moves towards rank 1: its guessing entropy wanders between 131 and 167, in the range of a blind guess, whose average is 128.5. The MLP and the template with per-class covariances both find the key, at about 200 traces for rank close to 1. Figure 5 shows the three curves.

![Guessing entropy against the number of attack traces from 1 to 1000, both axes logarithmic, for the masked device. Logistic regression stays between about 130 and 170 at every N. The MLP and the template with one covariance per class both fall from above 100 at one trace to 1 by about 500 traces, the template slightly ahead.](figures/masked-ge.svg)

*Figure 5. Against first-order masking, the linear model fails and the two nonlinear models succeed.*

**Why masking makes the attack harder.** Without masking and with twice the noise, the logistic model needs about 20 traces and 20,000 profiling traces; with masking, the MLP needs a few hundred traces and 50,000 profiling traces at half the noise. Three effects add up. The model must be nonlinear, so it has more parameters and needs more profiling data. The second-order signal is a product of two noisy samples, and the noise of a product grows with the product of the two noise variances, so each trace carries much less information. And the attacker must find which samples to combine, which the SNR no longer reveals. With $d$ shares the secret appears only in the joint behaviour of $d$ samples, and [the cost of higher orders](/masking-in-software#second-order) grows quickly with $d$ when the noise is large.

Deep learning did not break masking as a principle. Masure, Dumas and Prouff proved that Boolean masking and shuffling remain sound countermeasures against deep-learning attacks, as they are against classical ones. What deep learning removed is the attacker's need to know where the shares leak and how to combine them: the network learns the combination from labelled traces, and an evaluator must assume that a well-equipped attacker will find it.

> [!DEEPER] Going deeper
> **The second-order feature in numbers.** For a centred product $c = (t_4 - 4)(t_{11} - 4)$ of the two noisy samples, the mean given $v$ is $(4 - \mathrm{HW}(v))/2$, between $+2$ for $v = 0$ and $-2$ for weight 8, while the variance of $c$ is about $(2 + \sigma^2)^2$, since each centred sample has variance $2 + \sigma^2$ and the two are nearly uncorrelated. The SNR of $c$ with Hamming-weight classes is therefore about $\mathrm{Var}[(4 - h)/2] / (2 + \sigma^2)^2 = 0.5/(2 + \sigma^2)^2$, which is 0.099 for $\sigma = 0.5$ and 0.056 for $\sigma = 1$. An unmasked sample with $\sigma = 1$ has SNR 2. A second-order attack can use exactly this product, as [second-order CPA](/masking-in-software#second-order) does; a network finds an equivalent combination without being told.

<Quiz id="q5" />

## Defences and how deep-learning attacks are evaluated {#evaluation}

The countermeasures against machine-learning attacks are the countermeasures against templates, judged against a stronger attacker.

- **Masking of higher order.** Each extra share forces the model to combine one more sample, and with enough noise the number of traces grows by a large factor per order. It costs area and time: the [masking chapters](/masking-in-software#order) give the cost of the order.
- **Hiding.** [Shuffling](/hiding-countermeasures#shuffling) and [random delays](/hiding-countermeasures#random-delays) spread the leak over many positions in time. A convolutional network removes much of the protection that delays give against a template, so an evaluation must use one before claiming a benefit; shuffling, which changes which S-box is computed when, still multiplies the number of traces.
- **[Noise](/hiding-countermeasures#noise) and lower signal.** Both reduce the perceived information that any model can extract from one trace, so every attack needs more traces.

**How evaluations use deep learning.** Benadjila, Prouff, Strullu, Cagli and Dumas published in 2020 (Journal of Cryptographic Engineering) a study of multilayer perceptrons and convolutional networks against masked AES and released the traces as the ASCAD database, so that results could be compared and reproduced. ASCAD holds electromagnetic traces of a first-order masked AES on an 8-bit ATMega8515 microcontroller under a fixed key: 50,000 profiling traces and 10,000 attack traces of 700 samples each around the targeted S-box operation, with versions artificially desynchronised by up to 50 and 100 samples. They found that the design approach of the VGG-16 image classifier also gives good networks for side-channel traces. The database is now the common benchmark of the field, and the survey by Picek, Perin, Mariot, Wu and Batina (ACM Computing Surveys, 2023) reviews the results on it and on other public datasets.

The common mistakes in deep-learning evaluations are:

- **Reporting accuracy instead of guessing entropy**, as shown above.
- **Testing on profiling traces.** A network that has memorised its training data looks perfect on it. The guessing entropy must be computed on traces the network never saw, ideally from a separate device, and the validation set used for early stopping must be separate from both.
- **Ignoring portability.** The profiling device and the target are different chips, as the [template threat model](/template-and-profiled-attacks#threat-model) already warned. Manufacturing variation, temperature and the measurement setup shift the leakage, so a model tuned to one chip can fail on another. Profiling on several devices and attacking a different one gives a realistic estimate.
- **Hiding the search budget.** A result found after trying many architectures is a result of the search as well as of the final network, and the number of settings tried should be reported.
- **Reading a failure as security.** If the networks the evaluator tried did not find the key within $N$ traces, that bounds those attacks only. A better architecture, more profiling traces or a different label can succeed.

<Quiz id="q6" />

## A last exercise {#exercise}

Return to the 2-bit cipher with $S = [2, 0, 3, 1]$ and Hamming-weight labels. The classes are weights 0, 1 and 2, with priors $1/4$, $1/2$ and $1/4$, since of the four 2-bit values one has weight 0, two have weight 1 and one has weight 2. A useless classifier returns the prior $(1/4, 1/2, 1/4)$ for every trace. One trace with plaintext 0 is recorded.

1. Compute the score of each guess without dividing by the prior.
2. Compute it with the division.
3. Which result is correct, and what goes wrong in the other?

> [!SOLUTION] Show solution
> 1. Guess $g$ predicts the class $\mathrm{HW}(S(0 \oplus g))$. The S-box outputs for $g = 0, 1, 2, 3$ are 2, 0, 3 and 1, with weights 1, 0, 2 and 1. The classifier gives these classes the probabilities $1/2$, $1/4$, $1/4$ and $1/2$, so without division guesses 0 and 3 score $1/2$ and guesses 1 and 2 score $1/4$.
> 2. Dividing each probability by its class prior gives
>
>    $$
>    \frac{1/2}{1/2} = \frac{1/4}{1/4} = \frac{1/4}{1/4} = \frac{1/2}{1/2} = 1 ,
>    $$
>
>    so all four guesses score 1 and are tied.
> 3. The divided scores are correct. The classifier knows nothing about the trace, so no guess should be preferred, and the tie expresses exactly that. Without the division the attack prefers the guesses whose predicted weight is the common weight 1, a preference that comes from the label distribution and not from the device. With random plaintexts this extra term favours no guess on average, but it adds a random amount to every score, and its spread grows like the square root of the number of traces, so the attack needs more traces than it should, and on an unlucky set of plaintexts it pushes the true key down.

<Quiz id="q7" />

The next chapter moves from the power supply to the [electromagnetic field](/electromagnetic-analysis) around a chip, where a small probe can [pick out the leak of a single block of logic](/electromagnetic-analysis#localisation), and where the traces are again a classification problem for the methods of this chapter.

## Sources {#sources}

- Hospodar, Gierlichs, De Mulder, Verbauwhede and Vandewalle, "Machine Learning in Side-Channel Analysis: A First Study", Journal of Cryptographic Engineering, 2011.
- Lerman, Bontempi and Markowitch, "Power Analysis Attack: An Approach Based on Machine Learning", International Journal of Applied Cryptography, 2014.
- Maghrebi, Portigliatti and Prouff, "Breaking Cryptographic Implementations Using Deep Learning Techniques", SPACE 2016.
- Cagli, Dumas and Prouff, "Convolutional Neural Networks with Data Augmentation Against Jitter-Based Countermeasures", CHES 2017.
- Picek, Heuser, Jovic, Bhasin and Regazzoni, "The Curse of Class Imbalance and Conflicting Metrics with Machine Learning for Side-channel Evaluations", IACR Transactions on Cryptographic Hardware and Embedded Systems, 2019.
- Masure, Dumas and Prouff, "A Comprehensive Study of Deep Learning for Side-Channel Analysis", IACR Transactions on Cryptographic Hardware and Embedded Systems, 2020.
- Benadjila, Prouff, Strullu, Cagli and Dumas, "Deep Learning for Side-Channel Analysis and Introduction to ASCAD Database", Journal of Cryptographic Engineering, 2020.
- Picek, Perin, Mariot, Wu and Batina, "SoK: Deep Learning-based Physical Side-channel Analysis", ACM Computing Surveys, 2023.
