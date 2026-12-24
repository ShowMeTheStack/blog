---
title: "Probability, Expectation and the Born Rule"
slug: "probability-and-the-born-rule"
date: "2026-12-24"
updated: "2026-12-24"
description: "The probability a quantum programmer needs: events, Bayes' rule, independence, expectation and variance, the binomial law behind repeated shots, the birthday bound, statistical distance and negligible chances, and the Born rule that turns amplitudes into probabilities."
tags: [quantum-computing, probability, bayes, expectation, variance, binomial, birthday-paradox, statistical-distance, born-rule, measurement]
series: "quantum-computing"
series_order: 8
teaches: [qc-sample-spaces-and-events, qc-conditional-probability-and-bayes, qc-independence, qc-expectation-and-variance, qc-binomial-distribution, qc-shots-and-law-of-large-numbers, qc-birthday-paradox, qc-statistical-distance, qc-negligible-probability, qc-born-rule, qc-observables-and-expectation-values, qc-probability-vs-amplitude-vectors]
mentions: [qc-probability-vectors, qc-stochastic-matrices, qc-interference, qc-hadamard-gate, qc-unitary-matrix, qc-hermitian-matrix, qc-tensor-product, qc-bloch-sphere, qc-stern-gerlach, ml-kem, collision-resistance]
prerequisites: [matrices-as-transformations, vectors-and-dirac-notation, randomness-and-reversible-computing]
merged_from: []
---

When a quantum computer finishes a calculation, someone measures its qubits, and the answer comes out at random. Run the same circuit again and you may get a different string of bits. Quantum theory predicts how likely each string is; which one appears on a given run is left to chance. Reading a quantum algorithm, judging how many times to repeat it, or deciding whether a cipher survives a quantum attack all need the language of probability.

This chapter builds that language from the start: events and their rules, conditioning and Bayes' rule, expectation and variance, the binomial law that governs repeated runs, the birthday bound behind every collision attack, and the way cryptographers measure how far apart two distributions are. The last two sections meet the **Born rule**, which turns the complex amplitudes of the [earlier chapters](/vectors-and-dirac-notation) into probabilities, and compare the vectors of quantum theory with the probability vectors of [classical randomness](/randomness-and-reversible-computing#unsure-bit).

The programs are small learning models in Python; real quantum software and real cryptography use tested libraries.

## Outcomes, events and the rules {#rules}

Every probability question starts with a list of what can happen. A coin toss can land heads or tails, a die shows one of six faces, and a register of $n$ bits holds one of $2^n$ strings. That list is the **sample space**, written $\Omega$ (capital omega). A question such as "is the die even?" picks out some of the outcomes, and the set it picks out is an **event**.

> [!DEFINITION] Sample space, event, distribution
> The sample space $\Omega$ is the set of possible outcomes, such as $\{H, T\}$ when tossing a coin, $\{1, \dots, 6\}$ when rolling a die, or $\{0,1\}^n$ when reading $n$ bits. Any subset $E \subseteq \Omega$ counts as an event, for example the even faces $\{2, 4, 6\}$. A probability distribution gives each outcome a number $\Pr[\omega] \ge 0$ with $\sum_{\omega} \Pr[\omega] = 1$, and an event's probability adds up the probabilities of the outcomes inside it,
> $$\Pr[E] = \sum_{\omega \in E} \Pr[\omega].$$

A few rules follow straight from the definition. The whole sample space has probability 1 and the empty event has probability 0. If two events share no outcomes, their probabilities add. If they overlap, adding counts the shared outcomes twice, so you subtract them once:

$$
\Pr[E \cup F] = \Pr[E] + \Pr[F] - \Pr[E \cap F].
$$

This is the **inclusion-exclusion** rule. Take a fair die, $E$ = "even" $= \{2,4,6\}$ and $F$ = "at most 4" $= \{1,2,3,4\}$. Then $\Pr[E] = 1/2$, $\Pr[F] = 2/3$, and the overlap $\{2, 4\}$ has probability $1/3$, so

$$
\Pr[E \cup F] = \tfrac12 + \tfrac23 - \tfrac13 = \tfrac56,
$$

which matches a direct count of the five faces in $\{1, 2, 3, 4, 6\}$.

When every outcome is equally likely, each has probability $1/|\Omega|$, where $|\Omega|$ is the number of outcomes. This is the **uniform** distribution. Cryptographers write $x \leftarrow \Omega$ for "draw $x$ uniformly from $\Omega$", so a 128-bit key chosen this way is one of $2^{128}$ strings, each with probability $2^{-128}$.

### Conditioning and Bayes' rule {#bayes}

Often you learn something partial: the die is at most 4, or the wire delivered a 1. **Conditioning** updates the probabilities to take the news into account. Outcomes outside $F$ are now impossible, so they drop out, and the survivors are scaled up so that they again sum to 1:

$$
\Pr[E \mid F] = \frac{\Pr[E \cap F]}{\Pr[F]}, \qquad \Pr[F] > 0 .
$$

The sample space has shrunk to $F$, and $\Pr[F \mid F] = 1$ as it should. When $\Pr[F] = 0$ the formula divides by zero and the conditional probability is undefined: you cannot update on news that cannot happen.

The definition can be read in two directions. Multiplying out gives $\Pr[E \mid F]\Pr[F] = \Pr[E \cap F]$, and the same intersection is also $\Pr[F \mid E]\Pr[E]$. Setting the two equal and dividing by $\Pr[F]$ gives **Bayes' rule**,

$$
\Pr[E \mid F] = \frac{\Pr[F \mid E]\,\Pr[E]}{\Pr[F]},
$$

valid when both events have positive probability. The denominator usually comes from the **law of total probability**: if the events $E_1, E_2, \dots$ split $\Omega$ into pieces that do not overlap, then $F$ happens through exactly one of them, and

$$
\Pr[F] = \sum_i \Pr[F \mid E_i]\,\Pr[E_i].
$$

> [!EXAMPLE] A noisy wire
> A sender transmits 0 with probability 0.7 and 1 with probability 0.3. The wire flips each bit with probability 0.1. You receive a 1. How likely is it that a 0 was sent?
>
> The 1 arrives in two ways: a 0 was sent and flipped, or a 1 was sent and survived. Total probability gives
> $$\Pr[\text{receive } 1] = 0.1 \times 0.7 + 0.9 \times 0.3 = 0.07 + 0.27 = 0.34 .$$
> Bayes' rule then gives
> $$\Pr[\text{sent } 0 \mid \text{receive } 1] = \frac{0.1 \times 0.7}{0.34} \approx 0.206 .$$
> Before the bit arrived you believed "0 was sent" with probability 0.7; after seeing a 1, the belief has dropped to about 21%.

The prior matters. If you forgot the sender's habit and assumed 0 and 1 equally likely, the same received bit would give $0.1$ for "sent 0". The program below builds the whole table of joint outcomes with exact fractions and reads the answer off it.

```python title="bayes.py"
# A noisy channel as a table of joint outcomes, and Bayes' rule read off it.
from fractions import Fraction as F

prior = {0: F(7, 10), 1: F(3, 10)}        # what the sender tends to send
flip = F(1, 10)                           # the wire flips a bit with this probability

joint = {}                                # Pr[sent = s and received = r]
for s in (0, 1):
    for r in (0, 1):
        joint[s, r] = prior[s] * (flip if r != s else 1 - flip)
assert sum(joint.values()) == 1           # a distribution adds up to 1

got1 = joint[0, 1] + joint[1, 1]          # total probability of receiving 1
post0 = joint[0, 1] / got1                # Pr[sent 0 | received 1]
bayes = (flip * prior[0]) / got1          # the same thing by Bayes' rule
assert post0 == bayes
print("Pr[receive 1]          =", got1, "=", float(got1))
print("Pr[sent 0 | receive 1] =", post0, "~", round(float(post0), 3))
print("Pr[sent 1 | receive 1] =", 1 - post0, "~", round(float(1 - post0), 3))
```

```text id="bayes-out"
Pr[receive 1]          = 17/50 = 0.34
Pr[sent 0 | receive 1] = 7/34 ~ 0.206
Pr[sent 1 | receive 1] = 27/34 ~ 0.794
```

### Independence {#independence}

Two events are **independent** when knowing whether one happened leaves your odds for the other unchanged: $\Pr[E \mid F] = \Pr[E]$. Multiplying by $\Pr[F]$ gives the form that also works when $\Pr[F] = 0$,

$$
\Pr[E \cap F] = \Pr[E]\,\Pr[F].
$$

The die events above pass this test, perhaps surprisingly: $\Pr[E]\Pr[F] = \tfrac12 \cdot \tfrac23 = \tfrac13$, which is exactly $\Pr[E \cap F]$. Knowing that the die is at most 4 leaves the chance of "even" at one half, because two of the four remaining faces are even.

Independence is a strong and special property. Take two fair bits $a$ and $b$ that are always equal, as if the second were a copy of the first. Each bit alone is fair, yet $\Pr[a = 0 \text{ and } b = 0] = 1/2$, while the product of the separate probabilities is $1/4$. The bits are perfectly correlated, and they fail the test badly.

For two independent bits with distributions $(p_0, p_1)$ and $(q_0, q_1)$, every joint probability is a product, $P_{ab} = p_a q_b$. The four numbers $p_0q_0, p_0q_1, p_1q_0, p_1q_1$ describe the pair completely. The [next chapter](/tensor-products-and-many-qubits) turns this rule into an operation on vectors, the tensor product, and uses it to describe several qubits at once.

<Quiz id="q1" />

## Expectation and variance {#expectation}

A **random variable** assigns a real number to every outcome; formally it is a function $X : \Omega \to \mathbb{R}$. The face of a die is one; the number of 1s in a measured bit string is another. Its **expectation** is the probability-weighted average, which you can compute outcome by outcome or value by value:

$$
E[X] = \sum_{\omega} X(\omega)\Pr[\omega] = \sum_{x} x\,\Pr[X = x].
$$

For a fair die, $E[X] = (1 + 2 + \dots + 6)/6 = 3.5$, a value the die never shows. The expectation is a long-run average, and it need not be a value that ever occurs.

Because an expectation is a sum, it splits over sums and lets constants out:

$$
E[aX + bY] = a\,E[X] + b\,E[Y].
$$

This **linearity** holds always, whether $X$ and $Y$ are independent or not. The expected total of two dice is $3.5 + 3.5 = 7$ even if the second die is glued to show the same face as the first.

The **variance** measures spread around the mean $\mu = E[X]$:

$$
\mathrm{Var}[X] = E\big[(X - \mu)^2\big], \qquad \sigma = \sqrt{\mathrm{Var}[X]} .
$$

The **standard deviation** $\sigma$ is measured in the units of $X$ itself, which makes it the number to quote. Expanding the square and using linearity, with $\mu$ a constant, gives a formula that is usually quicker:

$$
\begin{aligned}
\mathrm{Var}[X] &= E[X^2] - 2\mu E[X] + \mu^2 \\
&= E[X^2] - E[X]^2 .
\end{aligned}
$$

**A biased bit.** Let $X = 1$ with probability $p$ and $X = 0$ otherwise. Then $E[X] = 0 \cdot (1 - p) + 1 \cdot p = p$. Since $0^2 = 0$ and $1^2 = 1$, $X^2 = X$, so $E[X^2] = p$ too, and

$$
\mathrm{Var}[X] = p - p^2 = p(1 - p).
$$

The variance is zero when $p = 0$ or $p = 1$, where the bit is certain, and largest at $p = 1/2$, where it is $1/4$ and the bit is as unpredictable as a bit can be.

For independent variables two more identities hold. The double sum for $E[XY]$ factorises into two single sums, so $E[XY] = E[X]E[Y]$. Expanding $\mathrm{Var}[X + Y]$ leaves a cross term $2(E[XY] - \mu_X\mu_Y)$, which is then zero, so

$$
\begin{aligned}
\mathrm{Var}[X + Y] &= \mathrm{Var}[X] + \mathrm{Var}[Y],\\
\sigma_{X+Y} &= \sqrt{\sigma_X^2 + \sigma_Y^2}.
\end{aligned}
$$

Standard deviations combine like the sides of a right triangle, which is called adding in quadrature. Both identities need independence. Compare two independent fair bits with a bit and its copy:

<details><summary>Full program: a fair die, independent bits and a copied bit</summary>

```python title="moments.py"
# Expectation and variance by summing over outcomes, exactly, with fractions.
from fractions import Fraction as F
from itertools import product

def E(dist, f):                       # dist maps outcome -> probability
    return sum(p * f(w) for w, p in dist.items())

def Var(dist, f):
    mu = E(dist, f)
    return E(dist, lambda w: (f(w) - mu) ** 2)

die = {w: F(1, 6) for w in range(1, 7)}
print("die: E =", E(die, lambda w: w), " Var =", Var(die, lambda w: w))
assert Var(die, lambda w: w) == E(die, lambda w: w * w) - E(die, lambda w: w) ** 2

bit = {0: F(1, 2), 1: F(1, 2)}        # a fair bit
indep = {(a, b): bit[a] * bit[b] for a, b in product(bit, bit)}
copy = {(0, 0): F(1, 2), (1, 1): F(1, 2)}   # the second bit always equals the first
for name, d in (("independent", indep), ("copied", copy)):
    s = lambda w: w[0] + w[1]
    print(f"{name:>11}: E[X+Y] = {E(d, s)}  Var[X+Y] = {Var(d, s)}"
          f"  E[XY] = {E(d, lambda w: w[0] * w[1])}")
```

```text id="moments-out"
die: E = 7/2  Var = 35/12
independent: E[X+Y] = 1  Var[X+Y] = 1/2  E[XY] = 1/4
     copied: E[X+Y] = 1  Var[X+Y] = 1  E[XY] = 1/2
```

</details>

The expected sum is 1 in both cases, as linearity promises. The variances differ: $1/4 + 1/4 = 1/2$ for independent bits, but 1 for the copy, because $X + X = 2X$ has four times the variance of $X$.

<Quiz id="q2" />

## Counting heads: the binomial distribution {#binomial}

Flip a coin $N$ times, where each flip shows heads with probability $p$ regardless of the others, and call the head count $K$. Because the flips are independent, any one ordering with $k$ heads and $N - k$ tails occurs with probability $p^k(1-p)^{N-k}$. There are $\binom{N}{k}$ such sequences, one for each choice of which tosses are heads, so

$$
\begin{aligned}
\Pr[K = k] &= \binom{N}{k} p^k (1-p)^{N-k},\\
\binom{N}{k} &= \frac{N!}{k!\,(N-k)!} .
\end{aligned}
$$

This is the **binomial distribution**. Its mean and variance come almost free if you write $K = X_1 + \dots + X_N$, where $X_i$ is 1 when toss $i$ is heads and 0 otherwise. Each $X_i$ is the biased bit from the last section. Linearity gives $E[K] = Np$, and because the tosses are independent the variances add:

$$
\begin{aligned}
E[K] &= Np, \qquad \mathrm{Var}[K] = Np(1-p),\\
\sigma_K &= \sqrt{Np(1-p)} .
\end{aligned}
$$

The natural estimate of an unknown $p$ is the observed fraction $\hat p = K/N$ (read "p-hat"). Dividing by $N$ gives

$$
E[\hat p] = p, \qquad \sigma_{\hat p} = \sqrt{\frac{p(1-p)}{N}} \le \frac{1}{2\sqrt N} .
$$

The estimate is **unbiased**: on average it is right. The bound uses the fact that $p(1-p)$ never exceeds $1/4$. The important part is the $\sqrt N$ in the denominator. Ten times more tosses make the spread only $\sqrt{10} \approx 3.16$ times narrower.

![Bar chart for a coin whose heads probability p is 0.65, showing how likely each fraction of heads is. Amber bars for 20 tosses are wide apart, spread from about 0.3 to 1, with the tallest bar 0.184 at 0.65. Blue bars for 200 tosses are packed ten times closer and are lower, with the tallest 0.059 at 0.65, forming a narrow bell about three times thinner.](figures/binomial-spread.svg)

*Figure 1. The distribution of the observed fraction $K/N$ for $p = 0.65$, with 20 tosses and with 200.*

Figure 1 shows the two distributions for $p = 0.65$. With $N = 20$ the fraction spreads with standard deviation about 0.107; with $N = 200$ it is about 0.034. The blue bars are lower, but the distribution is more concentrated. The probability is shared among about ten times more possible values of $K$, so each bar gets less.

<details><summary>Full program: the binomial distribution and simulated shots</summary>

```python title="binomial.py"
# The binomial distribution for a coin with p = 0.65, and a simulated run of shots.
import math
import random

p = 0.65
for N in (20, 200):
    pmf = [math.comb(N, k) * p**k * (1 - p) ** (N - k) for k in range(N + 1)]
    assert abs(sum(pmf) - 1) < 1e-12
    mean = sum(k * q for k, q in enumerate(pmf))
    var = sum((k - mean) ** 2 * q for k, q in enumerate(pmf))
    top = max(range(N + 1), key=lambda k: pmf[k])
    print(f"N={N:3}: E[K]={mean:.1f} Var[K]={var:.2f} peak at K/N={top / N:.2f}"
          f" height {pmf[top]:.3f}  sd of K/N {math.sqrt(var) / N:.4f}")

random.seed(4)                         # fixed seed: the same run every time
for N in (100, 2500, 10000):
    heads = sum(random.random() < p for _ in range(N))
    print(f"{N:5} shots: estimate {heads / N:.4f}  (one sd = {math.sqrt(p * (1 - p) / N):.4f})")
```

</details>

```text id="binomial-out"
N= 20: E[K]=13.0 Var[K]=4.55 peak at K/N=0.65 height 0.184  sd of K/N 0.1067
N=200: E[K]=130.0 Var[K]=45.50 peak at K/N=0.65 height 0.059  sd of K/N 0.0337
  100 shots: estimate 0.6800  (one sd = 0.0477)
 2500 shots: estimate 0.6448  (one sd = 0.0095)
10000 shots: estimate 0.6533  (one sd = 0.0048)
```

### Shots and the price of precision {#shots}

One run of a quantum circuit followed by a measurement is called a **shot**. A single shot gives one outcome, a 0 or a 1 for one qubit, and nothing more. Quantum theory predicts probabilities, and those become visible only when you tally the results of many shots; the amplitudes behind them can never be read out directly. The best you can do is estimate $|\alpha|^2$ by counting, exactly like estimating the bias of a coin.

The $1/\sqrt N$ law therefore sets the cost of every quantum experiment. To pin down a probability within about $\pm\epsilon$, set the worst-case spread $1/(2\sqrt N)$ equal to $\epsilon$:

$$
N \approx \frac{1}{4\epsilon^2} .
$$

For $\epsilon = 0.01$ that is $1/(4 \times 10^{-4}) = 2500$ shots. One more decimal digit, $\epsilon = 0.001$, costs 100 times as many, 250,000 shots. The simulated runs above show the law at work: with 2500 shots the estimate 0.6448 lies within one standard deviation, 0.0095, of the true 0.65.

Two classical theorems describe what happens as $N$ grows. The **law of large numbers** says that $\hat p$ concentrates near $p$: the chance of being off by more than any fixed amount goes to zero. The **central limit theorem** adds the shape: for large $N$, $\hat p$ is distributed almost like a Gaussian bell curve centred at $p$ with width $\sigma_{\hat p}$, which is why the blue bars in Figure 1 already look like a bell.

> [!DEEPER] Going deeper
> Chebyshev's inequality turns the variance into a guarantee: for any $t > 0$, $\Pr[|\hat p - p| \ge t] \le \sigma_{\hat p}^2 / t^2 = p(1-p)/(N t^2)$. As $N$ grows the right side goes to zero for every fixed $t$, which proves the law of large numbers for coin tosses in one line. Sharper tail bounds (Chernoff and Hoeffding) shrink exponentially in $N$; the cryptography series covers them in [Markov, Chebyshev and Chernoff](/probability-for-cryptographers#tail-bounds).

<Quiz id="q3" />

## The birthday paradox {#birthday}

Gather people in a room one at a time. At what head count does a shared birthday become more likely than not? Most people guess somewhere near half of 365. The answer is 23.

Model it as $k$ independent uniform draws from $M$ values, and call two equal draws a **collision**. Count the chance that all draws differ: the first is free, the second must avoid one value, the third must avoid two, and so on, so

$$
\Pr[\text{all distinct}] = \prod_{i=0}^{k-1}\Big(1 - \frac{i}{M}\Big).
$$

For small $x$, $1 - x \approx e^{-x}$. Replacing each factor and adding the exponents, $0 + 1 + \dots + (k-1) = k(k-1)/2$, gives

$$
\begin{aligned}
\Pr[\text{collision}] &\approx 1 - e^{-k(k-1)/(2M)}\\
&\approx 1 - e^{-k^2/(2M)} .
\end{aligned}
$$

Setting this to one half and solving for $k$ gives the half point

$$
k_{1/2} \approx \sqrt{2M\ln 2} \approx 1.18\sqrt M .
$$

For $M = 365$ that is about 22.5, so 23 people suffice. The exact product gives 0.507 for 23 people and 0.994 for 60. The approximation assumes $i$ much smaller than $M$, which holds comfortably here.

![A rising S-shaped curve of the chance that two people share a birthday, for 0 to 70 people. Dashed red lines mark probability one half and 23 people, where the curve crosses one half. By 60 people the curve is almost at 1.](figures/birthday-curve.svg)

*Figure 2. The chance of a shared birthday against the number of people in the room.*

The guess is far off because it counts people, while collisions come from pairs. Twenty-three people form $23 \cdot 22/2 = 253$ pairs, and each pair matches with probability $1/365$. That is enough pairs to make a match more likely than not.

The same arithmetic sets the security of hash functions. A hash with an $n$-bit output has $M = 2^n$ possible values. Hashing about $\sqrt M = 2^{n/2}$ random inputs finds two with the same digest, so the collision resistance of an $n$-bit hash tops out at about $n/2$ bits. SHA-256 thus offers 128-bit collision resistance, reached after about $2^{128}$ evaluations. The best classical attack on a 256-bit elliptic curve, Pollard's rho, is also a collision search and costs about $2^{128}$ steps, which is why such a curve counts as 128-bit secure; the cryptography series explains [rho on a curve](/ecdlp-and-scalar-multiplication#rho). Both numbers return when Part V asks what a quantum computer does to them. The program below finds a real collision in SHA-256 cut down to its first 32 bits.

<details><summary>Full program: birthday collisions, exact and on SHA-256</summary>

```python title="birthday.py"
# The birthday paradox exactly, approximately, and on a hash cut down to 32 bits.
import hashlib
import math

def p_collision(k, M):                    # 1 - prod (1 - i/M), exact up to rounding
    distinct = 1.0
    for i in range(k):
        distinct *= 1 - i / M
    return 1 - distinct

for k in (23, 60):
    approx = 1 - math.exp(-k * (k - 1) / (2 * 365))
    print(f"k={k}: exact {p_collision(k, 365):.4f}  approx {approx:.4f}")
print(f"half point for M=365: {math.sqrt(2 * 365 * math.log(2)):.2f}")

M = 2**32                                 # keep only the first 4 bytes of SHA-256
seen = {}
for i in range(10**6):
    tag = hashlib.sha256(b"message %d" % i).digest()[:4]
    if tag in seen:
        break
    seen[tag] = i
print(f"first 32-bit collision: messages {seen[tag]} and {i}, both start {tag.hex()}")
print(f"predicted half point: {math.sqrt(2 * M * math.log(2)):.0f} hashes")
```

</details>

```text id="birthday-out"
k=23: exact 0.5073  approx 0.5000
k=60: exact 0.9941  approx 0.9922
half point for M=365: 22.49
first 32-bit collision: messages 43683 and 116758, both start dca35a58
predicted half point: 77163 hashes
```

A brute-force search for a particular 32-bit value would take about four billion tries. The collision appeared after about 117 thousand, the same order as the predicted half point.

<Quiz id="q4" />

## How far apart are two distributions? {#distance}

Cryptography constantly asks whether something an attacker sees, a ciphertext or a key stream, looks like true randomness. That question becomes precise once you can measure how different two distributions are.

> [!DEFINITION] Statistical distance
> For two distributions $P$ and $Q$ on the same sample space, the statistical distance (or total variation distance) is
> $$\Delta(P, Q) = \frac12 \sum_{\omega} \big|P(\omega) - Q(\omega)\big| .$$

The distance lies between 0 and 1. It is 0 exactly when $P = Q$, and 1 exactly when the two never give the same outcome, that is, when their supports do not overlap.

The distance has an operational meaning. Someone flips a fair coin, draws one sample from $P$ on heads or from $Q$ on tails, and hands you the sample. Whatever rule you use to guess which distribution it came from, you are right with probability at most

$$
\frac12 + \frac{\Delta(P, Q)}{2} .
$$

> [!PROOF]
> A guessing rule says "P" on some set $S$ of outcomes and "Q" elsewhere. It wins with probability $\tfrac12 P(S) + \tfrac12 (1 - Q(S)) = \tfrac12 + \tfrac12\big(P(S) - Q(S)\big)$. The difference $P(S) - Q(S)$ is largest when $S$ holds exactly the outcomes where $P(\omega) > Q(\omega)$, and then it equals $\sum_{P > Q} (P - Q)$. Both distributions sum to 1, so this positive part equals the negative part, and each is half of $\sum |P - Q|$, which is $\Delta$.

**A slightly bent coin.** Compare a fair coin $P = (1/2, 1/2)$ with $Q = (1/2 + \delta,\ 1/2 - \delta)$. Then $\Delta = \tfrac12(\delta + \delta) = \delta$. For $\delta = 2^{-10}$, one look at a toss lets you guess correctly with probability at most $1/2 + 2^{-11}$, which is barely better than a blind guess. With many tosses you can do better by estimating the bias, but the last section tells you the cost: the spread $1/(2\sqrt N)$ only shrinks to $\delta$ at $N = 1/(4\delta^2) = 2^{18}$ tosses, and to $\delta/2$, where the bias starts to stand out, at $N = 1/\delta^2 = 2^{20}$. A small distance can therefore stay hidden for a long time. The program tries every possible one-sample test on two coins and confirms the bound.

<details><summary>Full program: statistical distance and the best one-sample test</summary>

```python title="distance.py"
# Statistical distance, and the best one-sample test found by trying every test.
from fractions import Fraction as F
from itertools import product

def delta(P, Q):
    return sum(abs(P[w] - Q[w]) for w in P) / 2

def best_test(P, Q):                      # a test maps each outcome to a guess "P" or "Q"
    best = 0
    for guess in product("PQ", repeat=len(P)):
        rule = dict(zip(P, guess))
        win = sum(F(1, 2) * (P[w] if rule[w] == "P" else Q[w]) for w in P)
        best = max(best, win)
    return best

fair = {"H": F(1, 2), "T": F(1, 2)}
for d in (F(1, 4), F(1, 2**10)):
    bent = {"H": F(1, 2) + d, "T": F(1, 2) - d}
    D, win = delta(fair, bent), best_test(fair, bent)
    assert win == F(1, 2) + D / 2
    print(f"bias {d}: distance {D}, best guess wins with probability {win}")
```

</details>

```text id="distance-out"
bias 1/4: distance 1/4, best guess wins with probability 5/8
bias 1/1024: distance 1/1024, best guess wins with probability 1025/2048
```

### Negligible probabilities {#negligible}

Security claims are written in tiny probabilities. When a scheme offers **128-bit security**, each attempt by an attacker succeeds with probability around $2^{-128}$; put the other way, success takes around $2^{128}$ attempts. Such a number is called **negligible**: so small that we treat the event as never happening. The table makes the sizes concrete for an attacker who makes $10^9$ attempts per second.

| Probability | About | The same as | Time to one success |
|---|---|---|---|
| $2^{-20}$ | $1 \times 10^{-6}$ | 20 heads in a row | 1 millisecond |
| $2^{-32}$ | $2 \times 10^{-10}$ | 32 heads in a row | 4 seconds |
| $2^{-64}$ | $5 \times 10^{-20}$ | 64 heads in a row | 585 years |
| $2^{-80}$ | $8 \times 10^{-25}$ | 80 heads in a row | 38 million years |
| $2^{-128}$ | $3 \times 10^{-39}$ | 128 heads in a row | $1 \times 10^{22}$ years |
| $2^{-256}$ | $9 \times 10^{-78}$ | 256 heads in a row | $4 \times 10^{60}$ years |

The universe is about $1.4 \times 10^{10}$ years old, so the last two rows describe waits far longer than its whole history.

A negligible probability is small, and it is still larger than zero. A bound such as $2^{-128}$ holds under assumptions (the attacker has no better method than guessing, the key really is uniform), and it is an engineering margin chosen to be absurdly safe. Designers apply the same margin to accidental failures. ML-KEM, the post-quantum key-encapsulation standard, can in principle fail to decrypt a correctly formed ciphertext, and its parameters keep that chance below $2^{-138}$ for the smallest parameter set and lower still for the larger ones. A failure rate that low means an attacker cannot provoke failures often enough to learn anything from them. The formal definition of negligible (for each constant $c$, the probability eventually drops below $1/\lambda^c$ as the security parameter $\lambda$ grows) is taught in the cryptography series under [negligible advantage](/security-games#negligible).

<Quiz id="q5" />

## The Born rule {#born-rule}

Everything so far has been classical. Quantum theory adds one rule that connects its vectors to the probabilities of this chapter. A state of a quantum system is a unit vector written in an orthonormal basis $\{|i\rangle\}$,

$$
|\psi\rangle = \sum_i \alpha_i |i\rangle, \qquad \sum_i |\alpha_i|^2 = 1 ,
$$

where the complex numbers $\alpha_i$ are the **amplitudes**. The rule that turns them into probabilities is named after Max Born, who proposed it in 1926.

> [!IMPORTANT]
> **Born rule.** Measuring $|\psi\rangle$ in the basis $\{|i\rangle\}$ gives outcome $i$ with probability
> $$\Pr[i] = |\alpha_i|^2 = |\langle i|\psi\rangle|^2 .$$

The probabilities add to 1 precisely because the state is a unit vector. The second form uses the fact from [Dirac notation](/vectors-and-dirac-notation#dirac) that each amplitude is an inner product, $\alpha_i = \langle i|\psi\rangle$, and that form says something new: the rule depends on the basis you measure in. Measuring in another orthonormal basis $\{|v_k\rangle\}$ gives outcome $k$ with probability $|\langle v_k|\psi\rangle|^2$.

For now, take the rule as given. A later chapter shows the experiment that forces it on us, the Stern-Gerlach experiment, and the chapter on postulates makes it one of the axioms of quantum mechanics.

**One state, two bases.** Take $|+\rangle = (|0\rangle + |1\rangle)/\sqrt2$. In the basis $\{|0\rangle, |1\rangle\}$ both amplitudes are $1/\sqrt2$, so $\Pr[0] = |1/\sqrt2|^2 = 1/2$ and $\Pr[1] = 1/2$: a fair coin. In the [Hadamard basis](/vectors-and-dirac-notation#second-basis) $\{|+\rangle, |-\rangle\}$, $\langle +|+\rangle = 1$ and $\langle -|+\rangle = 0$, so $\Pr[+] = 1$ and $\Pr[-] = 0$: a certainty. One and the same state gives a fair coin toss in the first basis and a sure result in the second. No classical coin behaves like that, because a classical coin has only one way to be looked at.

A less symmetric state shows the squaring at work. For $\tfrac12|0\rangle + \tfrac{\sqrt3}{2}|1\rangle$, the probabilities are $(1/2)^2 = 1/4$ and $(\tfrac{\sqrt3}{2})^2 = 3/4$. The amplitudes themselves add to about 1.37, more than 1, which is a reminder that probability is the squared modulus of an amplitude.

<Quiz id="q6" />

### Observables and expectation values {#observables}

A measurement usually reports a number, such as an energy or a spin of $+1$ or $-1$. Quantum theory attaches such numbers to a Hermitian matrix $A$, called an **observable**. Its eigenvalues $\lambda_k$ are real and its eigenvectors $|v_k\rangle$ form an orthonormal basis (facts from [matrices as transformations](/matrices-as-transformations)), so $A$ can be written in **spectral form**,

$$
A = \sum_k \lambda_k\, |v_k\rangle\langle v_k| .
$$

Measuring $A$ means measuring in its eigenbasis and reporting $\lambda_k$ when outcome $k$ occurs, which by the Born rule has probability $|\langle v_k|\psi\rangle|^2$. The expectation of the reported number is therefore

$$
\begin{aligned}
\langle A\rangle &= \sum_k \lambda_k\, |\langle v_k|\psi\rangle|^2 \\
&= \sum_k \lambda_k\, \langle\psi|v_k\rangle\langle v_k|\psi\rangle \\
&= \langle\psi|A|\psi\rangle ,
\end{aligned}
$$

using $|z|^2 = z^* z$ and the spectral form in the last step. The variance follows the classical recipe, $\mathrm{Var}[A] = \langle A^2\rangle - \langle A\rangle^2$.

**A qubit.** Let $|\psi\rangle = \alpha|0\rangle + \beta|1\rangle$. The observable $Z = \mathrm{diag}(1, -1)$ has eigenvectors $|0\rangle$ and $|1\rangle$, so

$$
\langle Z\rangle = |\alpha|^2 - |\beta|^2 = \Pr[0] - \Pr[1].
$$

The observable $X$, with rows $(0, 1)$ and $(1, 0)$, has eigenvectors $|+\rangle$ and $|-\rangle$ with eigenvalues $+1$ and $-1$. Its matrix gives $X|\psi\rangle = \beta|0\rangle + \alpha|1\rangle$, so

$$
\langle X\rangle = \alpha^*\beta + \beta^*\alpha = 2\,\mathrm{Re}(\alpha^*\beta).
$$

For $|+\rangle$, $\langle Z\rangle = 0$ and $\langle X\rangle = 1$: the $Z$ result is a fair $\pm1$ coin and the $X$ result is always $+1$. The three averages $\langle X\rangle$, $\langle Y\rangle$ and $\langle Z\rangle$ return in the chapter on the Bloch sphere as the coordinates of a qubit's state. The program computes the probabilities and both forms of each expectation for the two states above.

```python title="born.py"
# The Born rule: probabilities in two bases, and expectation values two ways.
import numpy as np

ket0, ket1 = np.array([1, 0], complex), np.array([0, 1], complex)
plus, minus = (ket0 + ket1) / np.sqrt(2), (ket0 - ket1) / np.sqrt(2)
Z = np.array([[1, 0], [0, -1]], complex)
X = np.array([[0, 1], [1, 0]], complex)

def prob(v, psi):                          # |<v|psi>|^2; np.vdot conjugates v
    return abs(np.vdot(v, psi)) ** 2

def expect(A, psi):                        # <psi|A|psi> and the eigenvalue sum
    lam, V = np.linalg.eigh(A)             # A is Hermitian: real eigenvalues
    spectral = sum(l * prob(V[:, k], psi) for k, l in enumerate(lam))
    direct = np.vdot(psi, A @ psi)
    assert abs(direct - spectral) < 1e-12
    return round(direct.real, 12) + 0.0     # + 0.0 turns -0.0 into 0.0

for name, psi in (("plus", plus), ("tilted", 0.5 * ket0 + np.sqrt(3) / 2 * ket1)):
    assert abs(np.linalg.norm(psi) - 1) < 1e-12
    p01 = [prob(ket0, psi), prob(ket1, psi)]
    ppm = [prob(plus, psi), prob(minus, psi)]
    print(f"{name:>6}: Pr[0] = {p01[0]:.3f}  Pr[1] = {p01[1]:.3f}"
          f"  Pr[+] = {ppm[0]:.3f}  Pr[-] = {ppm[1]:.3f}")
    print(f"        <Z> = {expect(Z, psi):+.3f}  <X> = {expect(X, psi):+.3f}")
```

```text id="born-out"
  plus: Pr[0] = 0.500  Pr[1] = 0.500  Pr[+] = 1.000  Pr[-] = 0.000
        <Z> = +0.000  <X> = +1.000
tilted: Pr[0] = 0.250  Pr[1] = 0.750  Pr[+] = 0.933  Pr[-] = 0.067
        <Z> = -0.500  <X> = +0.866
```

For the tilted state, $\langle Z\rangle = 1/4 - 3/4 = -1/2$ and $\langle X\rangle = 2 \cdot \tfrac12 \cdot \tfrac{\sqrt3}{2} \approx 0.866$.

<Quiz id="q7" />

## Probability vectors and amplitude vectors {#two-kinds}

A probability vector and an amplitude vector both list one number per outcome, and both give the probabilities of a measurement. The comparison shows exactly where quantum theory departs from ordinary randomness.

| | Classical bit | Qubit |
|---|---|---|
| State | $(p_0, p_1)^T$, real, $p_i \ge 0$ | $(\alpha_0, \alpha_1)^T$, complex |
| Normalisation | $p_0 + p_1 = 1$ | $\lvert\alpha_0\rvert^2 + \lvert\alpha_1\rvert^2 = 1$ |
| Chance of outcome $i$ | $p_i$ | $\lvert\alpha_i\rvert^2$ |
| Operations | stochastic matrices | unitary matrices, $U^\dagger U = I$ |
| Undoing an operation | usually impossible | always, with $U^{-1} = U^\dagger$ |
| Paths can cancel | no | yes |
| Two systems | products of probabilities, the rule above (tensor product, next chapter) | tensor product, next chapter |

The two normalisations give the states different shapes, as Figure 3 shows. Probability vectors of a bit fill a straight segment, because the plain sum of the entries is 1 (the $L^1$ norm). Real amplitude vectors fill a circle, because the sum of the squares is 1 (the $L^2$ norm). The two marked points on the circle, at $30°$ above and below the axis, give the same probabilities, $\cos^2 30° = 0.75$ and $\sin^2 30° = 0.25$, yet they are different states, and measuring in the Hadamard basis tells them apart.

![Left: the probability vectors of a bit form the straight segment where p0 plus p1 equals 1, with the point 0.7, 0.3 marked. Right: real amplitude vectors form the unit circle; two points at 30 degrees above and 30 degrees below the horizontal axis are marked, and both give probabilities 0.75 and 0.25.](figures/norms.svg)

*Figure 3. Classical states lie on a segment, real amplitude states on a circle.*

**Mixing versus a Hadamard.** The classical operation that makes a bit fair is fair mixing, the stochastic matrix with every entry $1/2$. Its closest quantum relative is the Hadamard matrix, which acts on a qubit as a quantum gate:

$$
M = \begin{pmatrix} \tfrac12 & \tfrac12 \\ \tfrac12 & \tfrac12 \end{pmatrix}, \qquad
H = \frac{1}{\sqrt2}\begin{pmatrix} 1 & 1 \\ 1 & -1 \end{pmatrix}.
$$

Each turns a definite input into an even split: $M(1, 0)^T = (1/2, 1/2)^T$, and $H|0\rangle = |+\rangle$, whose measurement probabilities are also one half each. Apply them twice and they part ways. Every entry of $M^2$ is $\tfrac14 + \tfrac14 = \tfrac12$, so $M^2 = M$: a bit that has been mixed remains mixed, and the output carries no trace of the input. For the Hadamard,

$$
H^2 = \frac12\begin{pmatrix} 1 + 1 & 1 - 1 \\ 1 - 1 & 1 + 1 \end{pmatrix} = I ,
$$

so the second Hadamard undoes the first and returns $|0\rangle$ with certainty. The off-diagonal entry $1 \cdot 1 + 1 \cdot (-1) = 0$ is where the difference lives. Two contributions cancel, which can never happen when every entry is non-negative.

![Two trees of paths starting from 0. The top tree, fair mixing twice, has edges of weight 1/2, four leaves of weight 1/4, and both outcomes collect 1/4 plus 1/4 equals 1/2. The bottom tree, Hadamard twice, has edges 1 over root 2 except the red edge from 1 to 1, which is minus 1 over root 2. The leaf amplitudes are plus a half three times and minus a half once; outcome 0 collects 1 and outcome 1 collects 0.](figures/path-trees.svg)

*Figure 4. Two rounds of fair mixing and two Hadamards, drawn as trees of paths.*

Figure 4 draws the two calculations as trees. Each path from the root to a leaf multiplies its edge weights, and each final outcome collects all the paths that end there. In the classical tree all four path weights are $1/4$, and each outcome collects $1/4 + 1/4 = 1/2$. In the quantum tree the path through $|1\rangle$ and back to $|1\rangle$ carries the edge $-1/\sqrt2$. The two paths to $|0\rangle$ add to $\tfrac12 + \tfrac12 = 1$; the two paths to $|1\rangle$ give $\tfrac12 - \tfrac12 = 0$ and cancel. This cancellation is [interference](/complex-numbers-and-phase#interference), and it gives the rule for computing quantum probabilities: **add the amplitudes of all the ways an outcome can happen, then square**. Quantum algorithms are built so that the paths to wrong answers cancel and the paths to the right answer reinforce. Classical probabilities, being non-negative, can only pile up.

<details><summary>Full program: mixing and Hadamard as sums over paths</summary>

```python title="paths.py"
# Two rounds of fair mixing versus two Hadamards, as matrices and as sums over paths.
import numpy as np

M = np.array([[0.5, 0.5], [0.5, 0.5]])            # stochastic: columns add to 1
H = np.array([[1, 1], [1, -1]]) / np.sqrt(2)      # unitary: H^T H = I
assert np.allclose(M @ M, M) and np.allclose(H @ H, np.eye(2))

def paths(G, start, end):                         # every route start -> mid -> end
    return [(mid, G[mid, start] * G[end, mid]) for mid in (0, 1)]

for name, G in (("mixing", M), ("Hadamard", H)):
    for end in (0, 1):
        terms = paths(G, 0, end)
        total = sum(w for _, w in terms)
        shown = " ".join(f"{w:+.2f}" for _, w in terms)    # via 0, then via 1
        prob = total if G is M else total**2      # amplitudes are squared at the end
        print(f"{name:>8} 0->{end}: {shown} = {total:+.2f}  Pr {prob:.2f}")
```

</details>

```text id="paths-out"
  mixing 0->0: +0.25 +0.25 = +0.50  Pr 0.50
  mixing 0->1: +0.25 +0.25 = +0.50  Pr 0.50
Hadamard 0->0: +0.50 +0.50 = +1.00  Pr 1.00
Hadamard 0->1: +0.50 -0.50 = +0.00  Pr 0.00
```

> [!DEEPER] Going deeper
> Scott Aaronson, in *Quantum Computing Since Democritus* (2013), describes quantum mechanics as probability theory with the $L^1$ norm replaced by the $L^2$ norm, and stochastic maps replaced by the linear maps that preserve that norm. He also points out why the choice is so narrow. For the $L^p$ norm with $p$ other than 1 or 2, the only linear maps that preserve it are permutations of the entries combined with sign flips, which allow no interesting dynamics. Only $p = 1$ and $p = 2$ admit a rich family of norm-preserving maps. Whether that observation makes quantum mechanics inevitable is a question about the foundations of physics, and it remains open.

<Quiz id="q8" />

## A last exercise: two states with the same coin {#last-exercise}

Consider $|a\rangle = \tfrac35|0\rangle + \tfrac45|1\rangle$ and $|b\rangle = \tfrac35|0\rangle + \tfrac45 i\,|1\rangle$. Find each state's probabilities in the basis $\{|0\rangle, |1\rangle\}$, its values of $\langle Z\rangle$ and $\langle X\rangle$, and the probability of the outcome $+$ when measuring in the Hadamard basis. Then estimate how many shots in the Hadamard basis you need to tell the two states apart.

> [!SOLUTION] Show solution
> 1. Both states have $|\alpha|^2 = 9/25 = 0.36$ and $|\beta|^2 = 16/25 = 0.64$, so in the basis $\{|0\rangle, |1\rangle\}$ they are the same biased coin, and both have $\langle Z\rangle = 0.36 - 0.64 = -0.28$.
> 2. For $|a\rangle$, $\langle X\rangle = 2\,\mathrm{Re}(\tfrac35 \cdot \tfrac45) = 24/25 = 0.96$. For $|b\rangle$, $\alpha^*\beta = \tfrac35 \cdot \tfrac45 i$ is purely imaginary, so $\langle X\rangle = 0$.
> 3. Since $\langle X\rangle = \Pr[+] - \Pr[-]$ and the two add to 1, $\Pr[+] = (1 + \langle X\rangle)/2$. That gives $0.98$ for $|a\rangle$ and $0.5$ for $|b\rangle$.
> 4. The two outcome distributions in the Hadamard basis are $(0.98, 0.02)$ and $(0.5, 0.5)$, at statistical distance $0.48$. A single shot already gives a good guess, right with probability $1/2 + 0.48/2 = 0.74$. A handful of shots settles it: the expected numbers of $+$ outcomes differ by $0.48N$, far more than the spread $\tfrac12\sqrt N$ once $N$ reaches 10.
>
> The relative phase $i$ is invisible in one basis and obvious in the other.

The next chapter puts two or more qubits together and asks how their amplitudes combine, starting from the product rule for independent bits met in this chapter: [tensor products and many qubits](/tensor-products-and-many-qubits).

## Sources {#sources}

- M. Born, "Zur Quantenmechanik der Stoßvorgänge", *Zeitschrift für Physik* 37 (1926), the paper that introduced the probability reading of amplitudes.
- NIST, FIPS 203, *Module-Lattice-Based Key-Encapsulation Mechanism Standard* (2024), for the decapsulation failure rates of ML-KEM.
- S. Aaronson, *Quantum Computing Since Democritus*, Cambridge University Press (2013), chapter 9, for the $L^1$ and $L^2$ view of quantum mechanics.
- M. A. Nielsen and I. L. Chuang, *Quantum Computation and Quantum Information*, Cambridge University Press (2010), section 2.2, for the measurement postulate and observables.
