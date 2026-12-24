---
title: "Probability for Cryptographers: Bounds, Distances, Hybrids and Birthdays"
slug: "probability-for-cryptographers"
date: "2026-12-24"
updated: "2026-12-24"
description: "The discrete probability that security proofs and attack estimates rely on: key guessing, negligible functions, the union bound, Bayes' rule, statistical distance, the difference lemma and hybrid arguments, expectation and variance, the birthday bound behind collision attacks, and the Markov, Chebyshev and Chernoff tail bounds."
tags: [cryptography, probability, union-bound, bayes, statistical-distance, hybrid-argument, birthday-bound, chernoff-bound]
series: "cryptography"
series_order: 9
teaches: [crypto-probability-space, crypto-negligible-function, crypto-union-bound, crypto-conditional-probability-and-bayes, crypto-statistical-distance, crypto-difference-lemma, crypto-hybrid-argument, crypto-expectation-and-linearity, crypto-variance-and-binomial, crypto-birthday-bound, crypto-generalized-birthday, crypto-tail-bounds]
mentions: [prime-number-theorem, miller-rabin, sweet32, shattered, cbc-mode, security-games]
prerequisites: [primality-testing-and-factoring]
merged_from: []
---

Cryptography depends on randomness throughout. Keys are random strings, and randomised algorithms, from primality tests to encryption schemes that resist chosen-plaintext attacks, flip coins as they run. Security claims are statements about probability too. When a designer says that a 128-bit key resists brute force, that a 256-bit hash offers 128-bit collision resistance, or that a scheme fails "only with negligible probability", each claim is a sentence of probability theory, and each can be checked with a few tools.

This chapter collects those tools, each with the cryptographic problem that needs it: guessing keys, adding up failure chances, false alarms, the distance between two distributions, the two ways proofs move from a real system to an ideal one, expectation and variance, the birthday bound behind every collision attack, and the tail bounds that say how far a random count strays from its average. All of it is discrete probability, with finitely many outcomes, which covers keys, nonces, coin flips and hash outputs.

## Probability spaces and guessing keys {#spaces}

Before we can bound an attacker's chance of success, "chance" needs a precise meaning.

> [!DEFINITION] Discrete probability space
> Take a finite or countable set $\Omega$ of outcomes and a function $\Pr$ that gives each outcome $\omega$ a weight $\Pr[\omega] \ge 0$, with the weights adding up to one:
>
> $$\sum_{\omega \in \Omega} \Pr[\omega] = 1.$$
>
> The pair $(\Omega, \Pr)$ is a discrete probability space. Any subset $A \subseteq \Omega$ is called an **event**, and we find its probability by adding the weights inside it: $\Pr[A] = \sum_{\omega \in A} \Pr[\omega]$.

Toss a fair coin twice. The outcomes are $\Omega = \{HH, HT, TH, TT\}$, each with probability $1/4$. The event "at least one head" is the subset $\{HH, HT, TH\}$, so its probability is $3/4$.

The distribution that cryptography uses most is the **uniform** one, in which every outcome has probability $1/|\Omega|$. We write $\omega \xleftarrow{R} \Omega$ for "$\omega$ is chosen uniformly at random from $\Omega$". Generating a 128-bit key means $k \xleftarrow{R} \{0,1\}^{128}$: each of the $2^{128}$ strings is the key with probability $2^{-128}$.

Suppose an attacker tries $q$ different keys. The event "the real key is among the guesses" contains exactly $q$ outcomes, so

$$\Pr[\text{key found}] = \frac{q}{2^{k}}$$

for a $k$-bit key. The probability is exact, and it does not depend on which keys the attacker picks, because the uniform distribution gives every key the same weight. With $k = 128$ and $q = 2^{40}$ guesses, about a trillion, the chance is $2^{40}/2^{128} = 2^{-88}$. Even $2^{60}$ guesses succeed with probability only $2^{-68}$, which is why 128-bit keys are out of reach of classical brute force.

The uniform distribution is also the attacker's worst case. If a generator favours some keys, the attacker tries those first. The program below compares a uniform 12-bit key with one from a faulty generator that sets each bit to 1 with probability $1/4$. In both cases the attacker makes 100 guesses, choosing the most likely keys (for the faulty generator, those with the fewest 1 bits).

```python title="guess.py"
# Guessing a 12-bit key drawn uniformly, and one from a biased generator.
# A toy for learning; real keys come from the operating system's generator.
from fractions import Fraction
from itertools import product

K, Q = 12, 100                        # key bits, number of guesses
keys = list(product((0, 1), repeat=K))


def pr_uniform(key):
    return Fraction(1, 2 ** K)


def pr_biased(key):                   # each bit is 1 with probability 1/4
    ones = sum(key)
    return Fraction(1, 4) ** ones * Fraction(3, 4) ** (K - ones)


for name, pr in (("uniform", pr_uniform), ("biased", pr_biased)):
    best = sorted(keys, key=pr, reverse=True)[:Q]    # the Q most likely keys
    win = sum(pr(k) for k in best)
    print(f"{name:7s} key: Pr[found in {Q} guesses] = {float(win):.4f}")
print(f"q / 2^k = {Q}/{2 ** K} = {Q / 2 ** K:.4f}")
```

```text output-of="guess"
uniform key: Pr[found in 100 guesses] = 0.0244
biased  key: Pr[found in 100 guesses] = 0.4153
q / 2^k = 100/4096 = 0.0244
```

The same 100 guesses succeed 17 times more often against the biased generator. Its keys still have 12 bits, but a few of them carry most of the probability, so the effective search space is much smaller. This is why key generation starts from a uniform source.

## Negligible probabilities {#negligible}

A probability such as $2^{-88}$ is a concrete number for one key length. Theory needs a way to say "small" that holds for every key length at once and survives repeated attempts. The key length becomes a **security parameter** $\lambda$, and we ask how the attacker's chance shrinks as $\lambda$ grows.

> [!DEFINITION] Negligible function
> We call $f$ **negligible**, and write $f(\lambda) = \mathrm{negl}(\lambda)$, when each positive polynomial $p$ comes with a threshold $\lambda_0$ beyond which $f(\lambda) < 1/p(\lambda)$ holds for all $\lambda > \lambda_0$.

In words, a negligible function eventually drops below the reciprocal of any polynomial and stays there. The functions $2^{-\lambda}$ and $2^{-\lambda/2}$ are negligible, and so is $\lambda^3 \cdot 2^{-\lambda}$: an exponential decay overwhelms any polynomial factor in front of it.

The functions $1/\lambda$ and $1/\lambda^{100}$ are not negligible. For $1/\lambda^{100}$, take the polynomial $p(\lambda) = \lambda^{101}$: then $1/\lambda^{100} > 1/\lambda^{101}$ for every $\lambda > 1$, so the condition fails for this $p$. The value at $\lambda = 128$ is $2^{-700}$, which looks tiny, but the definition is about the rate of decay. An attacker who repeats a polynomial number of attempts, $\lambda^{100}$ of them, could push a success chance of $1/\lambda^{100}$ up to a constant.

Negligible functions are the right meaning of "effectively zero" because they are closed under polynomial repetition. If each attempt succeeds with negligible probability and an efficient attacker makes $t(\lambda)$ attempts for a polynomial $t$, the next section shows that the total chance is at most $t(\lambda) \cdot \mathrm{negl}(\lambda)$, which is still negligible. In practice, standards quote concrete figures such as $2^{-88}$; proofs use the asymptotic notion.

<Quiz id="q1" />

## The basic rules and the union bound {#union-bound}

Four rules follow directly from the definition of $\Pr[A]$ as a sum over outcomes.

- **Complement:** $\Pr[\bar A] = 1 - \Pr[A]$, where $\bar A$ is the set of outcomes outside $A$.
- **Monotonicity:** if $A \subseteq B$ then $\Pr[A] \le \Pr[B]$.
- **Inclusion-exclusion:** $\Pr[A \cup B] = \Pr[A] + \Pr[B] - \Pr[A \cap B]$.
- **Union bound:** for any events $A_1, \dots, A_k$,

$$\Pr[A_1 \cup \dots \cup A_k] \le \sum_{i=1}^{k} \Pr[A_i].$$

With the two coins, "at least one head" is the complement of $TT$, so its probability is $1 - 1/4 = 3/4$. Inclusion-exclusion gives the same answer: the events "first toss is a head" and "second toss is a head" each have probability $1/2$ and overlap in $HH$, so $1/2 + 1/2 - 1/4 = 3/4$. The union bound drops the overlap and gives only $\Pr \le 1$, which is true and loose.

For two events the union bound follows from inclusion-exclusion, because $\Pr[A \cap B] \ge 0$; induction extends it to $k$ events. It needs no independence and no knowledge of how the events overlap, and that is why it is the most used tool in security proofs. A proof typically says "the adversary wins only if bad event 1 or bad event 2 or ... happens", bounds each one separately, and adds. The result is often loose, but it is usually good enough.

A small example: a protocol is broken if the attacker finds a collision in its hash function or solves a discrete logarithm in its group. If each of these has probability at most $2^{-128}$, then

$$\Pr[\text{break}] \le 2^{-128} + 2^{-128} = 2^{-127}.$$

Combining the two assumptions costs one bit of security, and the bound remains negligible.

<Quiz id="q2" />

## Conditioning, independence and Bayes' rule {#conditional}

Security proofs often split into cases ("the adversary queried this value, or it did not"), and attack estimates often update a guess after seeing evidence. Both need conditional probability.

> [!DEFINITION] Conditional probability and independence
> For events $A$ and $B$ with $\Pr[B] > 0$, the probability of $A$ given $B$ is
>
> $$\Pr[A \mid B] = \frac{\Pr[A \cap B]}{\Pr[B]}.$$
>
> Events $A$ and $B$ are **independent** if $\Pr[A \cap B] = \Pr[A] \cdot \Pr[B]$, which for $\Pr[B] > 0$ is the same as $\Pr[A \mid B] = \Pr[A]$.

Given that two tosses show at least one head, the chance of two heads is $(1/4)/(3/4) = 1/3$. The two tosses are independent, since $\Pr[HH] = 1/4 = 1/2 \cdot 1/2$. In cryptography, independence is what fresh randomness buys: a new key for each experiment, new coins for each encryption. Security games rely on it, and the [hybrid argument](#hybrids) below needs it to change one part of an experiment while leaving the rest untouched.

**Total probability.** If events $B_1, \dots, B_m$ are disjoint, each has positive probability, and together they cover $\Omega$, then

$$\Pr[A] = \sum_{i=1}^{m} \Pr[A \mid B_i] \, \Pr[B_i].$$

In a proof, each $B_i$ is usually one case of the adversary's behaviour, analysed on its own.

**Bayes' rule.** Writing $\Pr[A \cap B]$ in two ways gives

$$\Pr[A \mid B] = \frac{\Pr[B \mid A] \, \Pr[A]}{\Pr[B]},$$

since both sides equal $\Pr[A \cap B]/\Pr[B]$. It turns "how likely is the evidence if the hypothesis holds" into "how likely is the hypothesis given the evidence".

Here is the standard warning example. A screening test detects a condition $D$ with $\Pr[+ \mid D] = 0.99$ and gives a false positive with $\Pr[+ \mid \bar D] = 0.02$. The condition is rare: $\Pr[D] = 0.001$. By total probability,

$$
\begin{aligned}
\Pr[+] &= 0.99 \cdot 0.001 + 0.02 \cdot 0.999\\
&= 0.00099 + 0.01998 = 0.02097,
\end{aligned}
$$

and Bayes' rule gives

$$\Pr[D \mid +] = \frac{0.00099}{0.02097} \approx 0.047.$$

A positive result means only about a 4.7% chance of having the condition. Figure 1 shows why with counts of people.

![A tree that splits 100,000 people into 100 who have the condition D and 99,900 who do not. Of the 100, 99 test positive and 1 tests negative. Of the 99,900, 1,998 test positive and 97,902 test negative. The two positive boxes are highlighted: 2,097 positives in all, of whom 99 have D.](figures/screening-tree.svg)

*Figure 1. The screening test as counts. False positives from the large healthy group swamp the true positives.*

Healthy people outnumber sick ones 999 to 1, so even a 2% false-positive rate produces about 20 false alarms for every true one. This **base-rate** effect matters wherever cryptography and security try to detect rare events: an intrusion detector that flags attacks, a spam filter, or a biometric matcher at a border. A detector with a small error rate can still be wrong about most of the cases it flags.

<details><summary>Full program: the screening example with exact fractions</summary>

```python title="bayes.py"
# The screening-test example with exact fractions, then as counts of people.
from fractions import Fraction as F

p_d = F(1, 1000)                  # Pr[D], the condition is rare
p_pos_d = F(99, 100)              # Pr[+ | D]
p_pos_h = F(2, 100)               # Pr[+ | not D], the false-positive rate

p_pos = p_pos_d * p_d + p_pos_h * (1 - p_d)       # total probability
post = p_pos_d * p_d / p_pos                       # Bayes' rule
print("Pr[+]     =", p_pos, "=", float(p_pos))
print("Pr[D | +] =", post, "=", round(float(post), 4))

people = 100_000
sick = people * p_d
print("sick and positive:   ", sick * p_pos_d)
print("healthy and positive:", (people - sick) * p_pos_h)
```

```text output-of="bayes"
Pr[+]     = 2097/100000 = 0.02097
Pr[D | +] = 11/233 = 0.0472
sick and positive:    99
healthy and positive: 1998
```

</details>

<Quiz id="q3" />

## Statistical distance {#statistical-distance}

Proofs often replace a real object by an ideal one, for example a key derived by some process by a truly uniform key. The question is then how much the replacement can change anything an observer sees. Statistical distance measures that.

> [!DEFINITION] Statistical distance
> For distributions $P$ and $Q$ on a finite set $S$,
>
> $$\Delta(P, Q) = \frac{1}{2} \sum_{s \in S} |P(s) - Q(s)| = \max_{A \subseteq S} |P(A) - Q(A)|.$$
>
> $P$ and $Q$ (more precisely, families of them indexed by $\lambda$) are **statistically indistinguishable** when $\Delta(P, Q)$ is negligible.

The two formulas agree. The largest gap $P(A) - Q(A)$ is reached by the event $A^* = \{s : P(s) > Q(s)\}$, which collects every positive difference. Both distributions sum to 1, so the positive differences and the negative ones have the same total, and each is half of $\sum |P(s) - Q(s)|$.

The second formula explains why the distance matters. A **distinguisher** is any procedure that looks at one sample and outputs 0 or 1, and its advantage is

$$\bigl|\Pr_{x \sim P}[D(x) = 1] - \Pr_{x \sim Q}[D(x) = 1]\bigr|.$$

The samples on which $D$ outputs 1 form an event $A$ (for a randomised $D$, average over its coins), so the advantage is at most $\Delta(P, Q)$. The bound holds for every distinguisher, however long it runs. Statistical indistinguishability is therefore stronger than the computational kind used for most of this series, which only limits distinguishers that run in reasonable time.

**Example.** Let $P$ be uniform on $n$-bit strings and let $Q$ be uniform on the strings that end in 0, as if the last bit of a generator were stuck. Then $P(s) = 2^{-n}$ for every $s$, while $Q(s) = 2^{-(n-1)}$ for the strings ending in 0 and $Q(s) = 0$ for the others. Each of the $2^{n-1}$ strings ending in 0 has gap $2^{-n}$, and so has each of the $2^{n-1}$ strings ending in 1, so

$$\Delta(P, Q) = \tfrac{1}{2}\bigl(2^{n-1} \cdot 2^{-n} + 2^{n-1} \cdot 2^{-n}\bigr) = \tfrac{1}{2}.$$

The best distinguisher reads the last bit and outputs 1 if it is 0. It outputs 1 always on samples from $Q$ and half the time on samples from $P$, an advantage of $1/2$. One stuck bit costs half of the maximum possible distance, however long the strings are. Figure 2 draws the case $n = 3$.

![Bar pairs for the eight 3-bit strings 000 to 111. Grey bars for the uniform distribution P all have height 1/8. Blue bars for Q have height 1/4 over the four strings ending in 0 and are absent over the four ending in 1. The caption formula reads delta of P and Q equals one half of 4 times 1/8 plus 4 times 1/8, which is 1/2.](figures/distance-bars.svg)

*Figure 2. Every string contributes a gap of 1/8, so the statistical distance is 1/2.*

The program checks the two formulas against each other by brute force. It computes half the $L_1$ distance and then tries every one of the events, that is, every subset of the eight strings.

```python title="distance.py"
# Statistical distance two ways: half the L1 distance, and the best event.
from fractions import Fraction
from itertools import combinations

N = 3
S = [format(i, f"0{N}b") for i in range(2 ** N)]      # the 8 strings of 3 bits
P = {s: Fraction(1, 2 ** N) for s in S}                # uniform
Q = {s: Fraction(1, 2 ** (N - 1)) if s[-1] == "0" else Fraction(0) for s in S}

half_l1 = sum(abs(P[s] - Q[s]) for s in S) / 2

best, best_event, events = Fraction(0), (), 0
for r in range(len(S) + 1):
    for A in combinations(S, r):                        # every event A
        events += 1
        gap = abs(sum(P[s] for s in A) - sum(Q[s] for s in A))
        if gap > best:
            best, best_event = gap, A
print("half the L1 distance:", half_l1)
print("events tried:", events)
print("largest |P(A) - Q(A)|:", best, "for A =", " ".join(best_event))
```

```text output-of="distance"
half the L1 distance: 1/2
events tried: 256
largest |P(A) - Q(A)|: 1/2 for A = 000 010 100 110
```

The best event is "the last bit is 0", exactly the test the distinguisher above uses.

<Quiz id="q4" />

## Games that differ on a bad event {#difference-lemma}

The [next chapter](/security-games) writes security definitions as games between a challenger and an adversary, and proofs as sequences of games, each a small change from the one before. Often two neighbouring games run the same code except when some rare event happens, for instance when a random value repeats. The following lemma, which Shoup named the difference lemma, turns that into a bound.

> [!THEOREM] Difference lemma
> Let $W_0$, $W_1$ and $F$ be events in one probability space, where $W_0$ is "game $G_0$ outputs 1" and $W_1$ is "game $G_1$ outputs 1". If the games behave identically unless $F$ happens, that is $W_0 \cap \bar F = W_1 \cap \bar F$, then
>
> $$\bigl|\Pr[W_0] - \Pr[W_1]\bigr| \le \Pr[F].$$

> [!PROOF]
> Split each probability on $F$: $\Pr[W_b] = \Pr[W_b \cap F] + \Pr[W_b \cap \bar F]$ for $b = 0, 1$. The second terms are equal by assumption, so the difference is $|\Pr[W_0 \cap F] - \Pr[W_1 \cap F]|$. Both numbers lie between 0 and $\Pr[F]$, so their difference is at most $\Pr[F]$.

A typical use: game $G_0$ answers each query with a fresh random 128-bit value, and $G_1$ is the same except that it behaves differently if two of those values coincide. The bad event $F$ is "some value repeats", and the [birthday bound](#birthday) below limits it to about $q^2/2^{129}$ after $q$ queries. The lemma then says that no adversary can tell the two games apart with advantage larger than that.

## Hybrid arguments {#hybrids}

Many definitions are easiest to prove for one message. Real systems encrypt millions. The hybrid argument carries a one-message result over to many messages.

Line up a chain of experiments $H_0, H_1, \dots, H_n$, the **hybrids**. $H_0$ is the real world, $H_n$ the ideal one, and consecutive hybrids differ in exactly one component. For $n$ encryptions, $H_i$ replaces the first $i$ ciphertexts by random strings and leaves the rest real. Let $p_i$ be the probability that a distinguisher $D$ outputs 1 in $H_i$. The sum $p_0 - p_n = \sum_{i=1}^{n} (p_{i-1} - p_i)$ telescopes, and the triangle inequality gives

$$|p_0 - p_n| \le \sum_{i=1}^{n} |p_{i-1} - p_i|.$$

If every consecutive gap is at most $\varepsilon$, the total gap is at most $n\varepsilon$. Figure 3 shows the chain for three encryptions.

![Four rows H0 to H3 and three columns for encryptions 1 to 3. Row H0 has all three real; H1 replaces the first with random; H2 the first two; H3 all three. Neighbouring rows differ in one cell, and a bracket between them is labelled at most epsilon. The total gap between H0 and H3 is at most 3 epsilon.](figures/hybrids-grid.svg)

*Figure 3. Hybrids for three encryptions. Each step changes one ciphertext from real to random.*

Read the other way round, the argument is a reduction. If $D$ tells $H_0$ from $H_n$ with advantage $\varepsilon$, then some consecutive pair has gap at least $\varepsilon/n$, since otherwise the sum would be smaller than $\varepsilon$. Hybrids $H_{i-1}$ and $H_i$ differ in the $i$-th ciphertext only, so an attacker on single-message security can embed its challenge at position $i$, fill the earlier positions with random strings and encrypt the later ones itself. Picking $i$ at random gives it advantage $\varepsilon/n$ on average. Filling in the other positions is possible when every ciphertext in the experiment is made with its own independent key and coins, so the attacker can generate the others itself. If many messages share one key the attacker cannot do this, and a single-message result does not carry over: the one-time pad is secure for one message and broken by two. If single-message advantage is negligible and $n$ is a polynomial, the many-message advantage is at most $n \cdot \mathrm{negl}$, which is negligible. Concretely, a one-message advantage of at most $2^{-100}$ and $2^{30}$ messages give a bound of $2^{-70}$.

<Quiz id="q5" />

## Random variables and expectation {#expectation}

Attack costs and key-generation times are numbers that depend on chance: how many candidates before a prime turns up, how many hashes before a collision. Such a number is a random variable.

> [!DEFINITION] Random variable and expectation
> A **random variable** is a function $X : \Omega \to \mathbb{R}$. Its **expectation** is $E[X] = \sum_{\omega \in \Omega} X(\omega) \Pr[\omega]$.

**Linearity of expectation** says that $E[aX + bY] = a\,E[X] + b\,E[Y]$ for any random variables $X$ and $Y$ and constants $a$ and $b$. It holds even when $X$ and $Y$ depend on each other, because the sum in the definition splits term by term. Its most useful form counts events: if $X$ is the number of events among $A_1, \dots, A_m$ that occur, then $X$ is a sum of indicator variables (each 1 if its event occurs, else 0) and $E[X] = \sum \Pr[A_i]$, whatever the dependence between the events. For $q$ uniform hash values with $N$ possible outputs, each of the $\binom{q}{2}$ pairs matches with probability $1/N$, so on average $\binom{q}{2}/N$ pairs collide.

**How long does a prime search take?** An RSA key needs large random primes, and the usual method draws random odd $k$-bit numbers until one passes a [primality test](/primality-testing-and-factoring). By the prime number theorem, a number near $x$ is prime with probability about $1/\ln x$. Near $2^k$ that is $1/(k \ln 2)$, and an odd candidate is twice as likely to be prime, so each candidate succeeds with probability

$$p \approx \frac{2}{k \ln 2}.$$

The number of candidates $T$ up to and including the first prime is **geometric**: $\Pr[T = t] = (1-p)^{t-1} p$. Its expectation follows from one step of the search: one candidate is always drawn, and with probability $1 - p$ the search starts over, so $E[T] = 1 + (1-p)\,E[T]$, which gives $E[T] = 1/p$. For 1024-bit primes,

$$E[T] = \frac{k \ln 2}{2} = \frac{1024 \cdot 0.693}{2} \approx 355.$$

The program checks the density by counting the primes among all odd 24-bit numbers, then runs 100 searches for 1024-bit primes.

<details><summary>Full program: prime density and simulated prime searches</summary>

```python title="primes.py"
# How often is a random odd k-bit number prime? An exact count for k = 24,
# the estimate 2 / (k ln 2), and simulated searches for 1024-bit primes.
# A toy for learning; real systems use a vetted library's prime generator.
import math
import random

k = 24
sieve = bytearray([1]) * 2 ** k                # sieve of Eratosthenes below 2^24
sieve[0] = sieve[1] = 0
for p in range(2, 2 ** (k // 2) + 1):
    if sieve[p]:
        sieve[p * p::p] = bytes(len(range(p * p, 2 ** k, p)))
odd = range(2 ** (k - 1) + 1, 2 ** k, 2)
frac = sum(sieve[n] for n in odd) / len(odd)
print(f"k = {k}: {sum(sieve[n] for n in odd)} primes among {len(odd)} odd numbers")
print(f"  fraction {frac:.4f}, estimate 2/(k ln 2) = {2 / (k * math.log(2)):.4f}")

SMALL = math.prod(p for p in range(3, 1000) if sieve[p])   # odd primes below 1000


def probable_prime(n):                         # trial division, then Miller-Rabin
    if math.gcd(n, SMALL) != 1:
        return False
    d, s = n - 1, 0
    while d % 2 == 0:
        d, s = d // 2, s + 1
    for a in (2, 3, 5, 7, 11, 13, 17, 19, 23, 29, 31, 37):
        x = pow(a, d, n)
        if x in (1, n - 1):
            continue
        for _ in range(s - 1):
            x = x * x % n
            if x == n - 1:
                break
        else:
            return False
    return True


assert probable_prime(2 ** 127 - 1) and not probable_prime(2 ** 128 + 1)
k = 1024
print(f"k = {k}: expected candidates k ln 2 / 2 = {k * math.log(2) / 2:.1f}")
rng = random.Random(2026)                      # fixed seed: the same searches every run
counts = []
for _ in range(100):
    t = 1
    while not probable_prime(rng.getrandbits(k - 2) << 1 | 1 << (k - 1) | 1):
        t += 1
    counts.append(t)
print(f"  100 searches: mean {sum(counts) / len(counts):.1f} candidates,",
      f"fewest {min(counts)}, most {max(counts)}")
```

```text output-of="primes"
k = 24: 513708 primes among 4194304 odd numbers
  fraction 0.1225, estimate 2/(k ln 2) = 0.1202
k = 1024: expected candidates k ln 2 / 2 = 354.9
  100 searches: mean 347.5 candidates, fewest 2, most 2075
```

</details>

The estimate is close: 0.1202 against a true fraction of 0.1225 at 24 bits. The 100 searches average 347.5 candidates, near the predicted 355, but one search finished after 2 candidates and another needed 2075. The mean alone hides that spread, which is the subject of the next section.

## Variance and the binomial distribution {#variance}

> [!DEFINITION] Variance
> The **variance** of $X$ is $\mathrm{Var}[X] = E\bigl[(X - E[X])^2\bigr] = E[X^2] - E[X]^2$, and its **standard deviation** is $\sigma = \sqrt{\mathrm{Var}[X]}$.

For independent $X$ and $Y$, $\mathrm{Var}[X + Y] = \mathrm{Var}[X] + \mathrm{Var}[Y]$. Unlike linearity of expectation, this needs independence: with $Y = X$ the left side is $\mathrm{Var}[2X] = 4\,\mathrm{Var}[X]$, twice the right side.

A **Bernoulli** variable with parameter $p$ is 1 with probability $p$ and 0 otherwise. Since $X^2 = X$, $E[X] = E[X^2] = p$ and

$$\mathrm{Var}[X] = p - p^2 = p(1 - p),$$

which is largest, $1/4$, at $p = 1/2$. The sum of $n$ independent Bernoulli($p$) variables is **binomial**, and by the two addition rules it has $E = np$ and $\mathrm{Var} = np(1-p)$.

Apply this to guessing. An attacker makes $n$ independent random guesses at a $k$-bit key, each right with probability $p = 2^{-k}$, and $S$ counts the hits. Then $E[S] = n\,2^{-k}$ and $\sigma = \sqrt{n\,2^{-k}(1 - 2^{-k})} \approx \sqrt{n\,2^{-k}}$. For $n = 2^{40}$ and $k = 128$ this is $E[S] = 2^{-88}$ and $\sigma \approx 2^{-44}$. The standard deviation is far larger than the mean, as it is for any rare event: almost every run finds nothing, and a very rare run finds the key.

Spread matters for definitions as well. A method whose average cost is high but whose cost varies widely will sometimes succeed far sooner than the average suggests, as the 2-candidate prime search did. Security definitions therefore bound the largest success probability that any adversary reaches within a stated amount of work. That covers the lucky runs which an expected-cost figure averages away: an attack that costs $2^{80}$ operations on average but succeeds with probability $2^{-40}$ after only $2^{10}$ operations is a real threat, and only a maximum over adversaries and budgets shows it.

<Quiz id="q6" />

## The birthday bound {#birthday}

Collisions appear throughout cryptography: two messages with the same hash, two encryptions with the same nonce, two ciphertext blocks that happen to be equal. The birthday bound says how many random values it takes before two coincide.

> [!THEOREM] Birthday bound
> Pick $q$ values from a set of size $N$, each one uniform and independent of the others. The chance that some two of them are equal satisfies
>
> $$1 - e^{-q(q-1)/2N} \;\le\; \Pr[\text{collision}] \;\le\; \frac{q(q-1)}{2N} \le \frac{q^2}{2N}.$$

The upper bound is the union bound over the $q(q-1)/2$ pairs, each of which collides with probability $1/N$. For the lower bound, the $i$-th new value must avoid the $i$ values before it, so

$$\Pr[\text{no collision}] = \prod_{i=1}^{q-1}\Bigl(1 - \frac{i}{N}\Bigr) \le \prod_{i=1}^{q-1} e^{-i/N} = e^{-q(q-1)/2N},$$

using $1 - x \le e^{-x}$. The exponent is about $q^2/2N$, so the collision probability depends on $q/\sqrt N$. At $q = \sqrt N$ it is already about $1 - e^{-1/2} \approx 0.39$. It reaches one half when $q^2/2N = \ln 2$, that is at

$$q \approx \sqrt{2 \ln 2} \cdot \sqrt N \approx 1.177 \sqrt N.$$

With birthdays, $N = 365$ and $q = 23$ people give $q(q-1)/2N = 506/730 \approx 0.693$, so the lower bound is $1 - e^{-0.693} \approx 0.50$, and the exact probability is 0.507. Since $\sqrt{365} \approx 19.1$, the number 23 is about $1.2 \sqrt{365}$. It feels small because the count that matters is the number of pairs, and 23 people form 253 of them. Figure 4 plots the exact probability and the union bound.

![For N = 365, the exact probability that q people include two with the same birthday rises in an S shape from 0, passes 0.507 at q = 23 and is near 1 by q = 60. The dashed union bound q(q-1)/2N lies above it and reaches 1 near q = 28.](figures/birthday-curve.svg)

*Figure 4. The birthday curve for N = 365. The union bound is close for small q and useless once it passes 1.*

<details><summary>Full program: the exact probability and both bounds</summary>

```python title="birthday.py"
# Collision probability for q uniform picks from N values: exact, and the
# two bounds 1 - exp(-q(q-1)/2N) <= Pr[collision] <= q(q-1)/2N.
import math


def exact(q, N):                       # 1 - (1 - 1/N)(1 - 2/N)...(1 - (q-1)/N)
    none = 1.0
    for i in range(q):
        none *= 1 - i / N
    return 1 - none


def lower(q, N):
    return 1 - math.exp(-q * (q - 1) / (2 * N))


def upper(q, N):
    return q * (q - 1) / (2 * N)


N = 365
for q in (10, 23, 30, 40):
    print(f"q = {q}: {lower(q, N):.4f} <= {exact(q, N):.4f} <= {upper(q, N):.4f}")
q_half = next(q for q in range(N) if exact(q, N) >= 0.5)
print("smallest q with Pr >= 1/2:", q_half)
print(f"sqrt(2 ln 2) = {math.sqrt(2 * math.log(2)):.4f}, times sqrt(365) = {math.sqrt(2 * math.log(2) * N):.2f}")
N = 2 ** 32
print(f"N = 2^32: q = {math.sqrt(2 * math.log(2) * N):.0f} gives {lower(77_163, N):.4f}")
```

```text output-of="birthday"
q = 10: 0.1160 <= 0.1169 <= 0.1233
q = 23: 0.5000 <= 0.5073 <= 0.6932
q = 30: 0.6963 <= 0.7063 <= 1.1918
q = 40: 0.8820 <= 0.8912 <= 2.1370
smallest q with Pr >= 1/2: 23
sqrt(2 ln 2) = 1.1774, times sqrt(365) = 22.49
N = 2^32: q = 77163 gives 0.5000
```

</details>

The theorem assumes uniform, independent draws. A skewed distribution collides sooner, so the uniform case is the attacker's hardest. Values that are not drawn independently can behave differently in either direction: a counter never repeats at all.

**A collision in a 32-bit hash.** Cut SHA-256 to its first 32 bits, so $N = 2^{32} \approx 4.3 \times 10^9$. One half is reached after about $1.2 \cdot 2^{16}$ hashes, 77,163 to be precise. The attack needs no cleverness: hash distinct messages and keep a table of the digests seen so far, until one repeats.

```python title="collide.py"
# Birthday attack on a 32-bit hash: SHA-256 cut to its first 4 bytes.
# A toy for learning; real systems use the full 256-bit digest.
import hashlib
import math


def h32(msg):
    return hashlib.sha256(msg).digest()[:4]


def first_collision(tag):
    seen = {}                                  # 32-bit digest -> message
    while True:
        msg = b"%s-%d" % (tag, len(seen))
        d = h32(msg)
        if d in seen:
            return len(seen) + 1, seen[d], msg
        seen[d] = msg


q, m1, m2 = first_collision(b"run0")
print("hashes computed:", q)
print(m1.decode(), "and", m2.decode(), "both give", h32(m1).hex())
print("full digests equal:", hashlib.sha256(m1).digest() == hashlib.sha256(m2).digest())
runs = [first_collision(b"run%d" % i)[0] for i in range(20)]
print("mean over 20 runs:", sum(runs) // len(runs))
print("sqrt(pi N / 2) for N = 2^32:", round(math.sqrt(math.pi * 2 ** 32 / 2)))
```

```text output-of="collide"
hashes computed: 71809
run0-60692 and run0-71808 both give ccc7b204
full digests equal: False
mean over 20 runs: 82436
sqrt(pi N / 2) for N = 2^32: 82137
```

The first run finds a collision after 71,809 hashes, and the mean over 20 runs is 82,436, close to the expected waiting time $\sqrt{\pi N/2}$. A machine computing $10^8$ hashes per second would finish in under a millisecond.

> [!DEEPER] Going deeper
>
> The expected number of draws until the first repeat is $E[T] = \sum_{q \ge 0} \Pr[T > q]$, where $\Pr[T > q]$ is the probability that the first $q$ draws are all different. By the product above this is about $e^{-q^2/2N}$, and the sum is close to the integral $\int_0^\infty e^{-x^2/2N}\,dx = \sqrt{\pi N/2} \approx 1.2533\sqrt N$. The median, $1.177\sqrt N$, is a little smaller than the mean because the waiting time has a long right tail.

## Birthday bounds on real primitives {#birthday-in-practice}

**Hash functions.** Generic collision search on an $n$-bit hash succeeds after about $2^{n/2}$ evaluations, so an $n$-bit hash offers at most $n/2$ bits of collision resistance. SHA-256 therefore gives $2^{128}$, and a hash meant to provide $b$ bits of security needs an output of at least $2b$ bits. Short digests offer essentially none: a 32-bit checksum such as CRC-32 collides after about $2^{16}$ tries, as the program showed, and a 64-bit output after about $2^{32}$, which takes seconds on a laptop. Collision resistance in practice starts at 256-bit outputs.

| Primitive | Bits $n$ | Birthday work $2^{n/2}$ | Status |
|---|---|---|---|
| MD5 | 128 | $2^{64}$ | collisions found in 2004 |
| SHA-1 | 160 | $2^{80}$ | collision shown in 2017 |
| SHA-256 | 256 | $2^{128}$ | no attack below generic |
| SHA-512 | 512 | $2^{256}$ | no attack below generic |
| AES block | 128 | $2^{64}$ blocks | rekey long before |
| 3DES block | 64 | $2^{32}$ blocks | insecure (Sweet32) |

The birthday figure is the generic cost, and cryptanalysis can beat it. Wang and colleagues found MD5 collisions in 2004 with a differential attack, and the SHAttered collision for SHA-1, announced by Stevens and colleagues in 2017, took about $2^{63.1}$ SHA-1 computations, far below the generic $2^{80}$.

**Block ciphers.** In CBC mode each ciphertext block is $C_i = E_K(P_i \oplus C_{i-1})$, and the blocks look like uniform $n$-bit values. Once two of them coincide, $C_i = C_j$, the inputs to $E_K$ were equal, so

$$P_i \oplus P_j = C_{i-1} \oplus C_{j-1},$$

and the attacker learns the XOR of two plaintext blocks from ciphertext alone. Counter-based modes leak in a related way, because their blocks never collide when truly random blocks sometimes would. Either way a key should encrypt well under $2^{n/2}$ blocks. For AES, with 128-bit blocks, that limit is $2^{64}$ blocks of 16 bytes, $2^{68}$ bytes or 256 EiB, which no single session approaches. For 3DES, with 64-bit blocks, it is $2^{32}$ blocks of 8 bytes, $2^{35}$ bytes or 32 GiB, which a long-lived connection can reach. The Sweet32 attack of Bhargavan and Leurent in 2016 did exactly that, recovering secret cookies from 3DES in HTTPS and secret data from Blowfish in OpenVPN.

> [!DEEPER] Going deeper: the generalised birthday problem
>
> Given $k$ lists of random $n$-bit values, suppose we want one value from each list whose XOR is zero. With $k = 2$ this is an ordinary collision and costs about $\sqrt N$ with $N = 2^n$. Wagner showed in 2002 that more lists make the problem much easier: merging the lists in pairs, keeping only partial matches at each level of a tree, takes work about $N^{1/(1 + \lg k)}$ when $k$ is a power of two. With $k = 4$ that is $N^{1/3}$; for $n = 128$, about $2^{42.7}$ in place of $2^{64}$. Constructions that combine several hash outputs or MACs by XOR, some hash-based signature designs, and parts of the analysis of post-quantum candidates have all had to account for this attack. It is one more reason why output lengths are chosen at twice the security level or more.

<Quiz id="q7" />

## Markov, Chebyshev and Chernoff {#tail-bounds}

An expectation says what happens on average. A security argument usually needs more: how likely a random count is to be far from its average. Three inequalities answer this, and each needs more information than the one before.

> [!THEOREM] Three tail bounds
> **Markov.** If $X \ge 0$ and $a > 0$, then $\Pr[X \ge a] \le E[X]/a$.
>
> **Chebyshev.** For any $X$ with finite variance and $t > 0$, $\Pr\bigl[|X - E[X]| \ge t\bigr] \le \mathrm{Var}[X]/t^2$.
>
> **Chernoff.** Let $X = X_1 + \dots + X_n$ for independent $X_i$ with values in $[0, 1]$, and $\mu = E[X]$. For $0 < \delta < 1$,
>
> $$\Pr[X \le (1-\delta)\mu] \le e^{-\mu\delta^2/2},$$
>
> and for $0 < \delta \le 1$,
>
> $$\Pr[X \ge (1+\delta)\mu] \le e^{-\mu\delta^2/3}.$$
>
> Together, $\Pr[|X - \mu| \ge \delta\mu] \le 2e^{-\mu\delta^2/3}$ for $0 < \delta < 1$.

> [!PROOF]
> For Markov, $E[X] \ge E[X \cdot \mathbf{1}_{X \ge a}] \ge a \Pr[X \ge a]$, because $X \ge 0$ everywhere and $X \ge a$ on the event. For Chebyshev, apply Markov to the non-negative variable $(X - E[X])^2$ with $a = t^2$. The Chernoff bounds apply Markov to $e^{sX}$ for a well-chosen $s$ and use independence to factor $E[e^{sX}]$ into a product.

Markov needs only non-negativity. Back to key guessing: if $X$ counts how many of $q$ random guesses hit a $k$-bit key, then $E[X] = q/2^k$, and Markov gives $\Pr[X \ge 1] \le q/2^k$, the same as the union bound. Chebyshev uses the variance, and Chernoff uses independence and boundedness to get a bound that falls exponentially in $\mu$.

**Example: a batch of prime candidates.** A key generator draws $n = 10k$ candidates, and to keep the arithmetic round, assume each is prime with probability $1/k$, independently (the [true rate](#expectation) of about $2/(k \ln 2)$ is higher, so the estimates below are cautious). The number of primes $X$ is binomial with $\mu = 10$. Running out, $X = 0$, lies below $(1-\delta)\mu$ for every $\delta < 1$, so Chernoff gives $\Pr[X = 0] \le e^{-\mu\delta^2/2}$ for all such $\delta$, and letting $\delta$ approach 1 gives $e^{-5} \approx 0.007$. Chebyshev, with $t = 10$, gives only about $0.1$. The program compares these with the exact binomial probabilities for $k = 1024$.

```python title="tails.py"
# Markov, Chebyshev and Chernoff against the exact binomial tail.
# X counts primes among n = 10k candidates, each prime with probability 1/k.
import math

k = 1024
n, p = 10 * k, 1 / k
mu, var = n * p, n * p * (1 - p)


def pmf(i):                                   # Pr[X = i], binomial
    return math.comb(n, i) * p ** i * (1 - p) ** (n - i)


print(f"mu = {mu:.0f}, variance = {var:.4f}")
print("Pr[X >= 20]")
print(f"  Markov     mu/20       <= {mu / 20:.4f}")
print(f"  Chebyshev  var/10^2    <= {var / 10 ** 2:.4f}")
print(f"  Chernoff   e^(-mu/3)   <= {math.exp(-mu / 3):.4f}")
print(f"  exact                   = {sum(pmf(i) for i in range(20, 80)):.4f}")
print("Pr[X = 0], no prime at all")
print(f"  Chebyshev  var/10^2    <= {var / 10 ** 2:.4f}")
print(f"  Chernoff   e^(-mu/2)   <= {math.exp(-mu / 2):.4f}")
print(f"  exact                   = {pmf(0):.1e}")
```

```text output-of="tails"
mu = 10, variance = 9.9902
Pr[X >= 20]
  Markov     mu/20       <= 0.5000
  Chebyshev  var/10^2    <= 0.0999
  Chernoff   e^(-mu/3)   <= 0.0357
  exact                   = 0.0034
Pr[X = 0], no prime at all
  Chebyshev  var/10^2    <= 0.0999
  Chernoff   e^(-mu/2)   <= 0.0067
  exact                   = 4.5e-05
```

![A bar chart on a logarithmic scale from 1 down to 0.001 of four values for Pr[X >= 20], where X is binomial with mean 10. Markov, which needs only X >= 0, gives 0.5. Chebyshev, which uses the variance, gives 0.0999. Chernoff, which needs independence, gives 0.0357. The exact tail is 0.0034.](figures/tail-bounds.svg)

*Figure 5. Bounds on the same upper tail. Each extra assumption buys a tighter bound.*

All three bounds are correct, and all three are loose; the exact tail is ten times smaller than the Chernoff bound. Markov is the weakest because it knows only that $X \ge 0$. Chebyshev adds the variance. Chernoff needs a sum of independent bounded terms and in return decays exponentially: doubling the batch to $20k$ candidates doubles $\mu$ and squares the failure bound to $e^{-10}$. That exponential decay is why Chernoff bounds appear wherever a proof repeats a randomised step and needs the failure chance to vanish quickly, from amplifying a probabilistic test by majority vote to results such as the leftover hash lemma used in key derivation. In proofs the same pattern holds as in Figure 5: the more a reduction can assume about the variables, the tighter the security bound it delivers.

<Quiz id="q8" />

## An exercise: sizing a batch of candidates {#exercise}

A key generator for 1024-bit primes draws a fixed batch of random odd candidates and tests them all. How large must the batch be for the chance of finding no prime to be at most $2^{-40}$? Use the density $p = 2/(k \ln 2)$ with the Chernoff bound, and then compare with the exact failure probability $(1-p)^n$.

> [!SOLUTION] Show solution
>
> 1. Each candidate is prime with probability $p = 2/(1024 \ln 2) \approx 0.002818$, so a batch of $n$ has $\mu = np$.
> 2. Chernoff gives $\Pr[X = 0] \le e^{-\mu/2}$. This is at most $2^{-40}$ when $\mu \ge 80 \ln 2 \approx 55.45$.
> 3. So $n \ge 55.45/p$, which is about 19,679.4, and a batch of 19,680 candidates suffices.
> 4. The exact failure probability is $(1-p)^n \le e^{-np}$, which is at most $2^{-40}$ once $np \ge 40 \ln 2 \approx 27.73$, that is $n \ge 27.73/p$, about 9,839.7, or 9,840 candidates.
> 5. The Chernoff bound asks for twice as many candidates as needed. Its factor $1/2$ in the exponent is the price of a bound that holds for every sum of independent bounded variables, whereas the exact calculation uses the binomial form itself.

The [next chapter](/security-games) puts these tools to work. It defines what it means to break a cipher, writes security as a game whose advantage must be negligible, and uses the union bound, the difference lemma and hybrids to prove that constructions meet that definition.

## Sources {#sources}

- Goldreich, *Foundations of Cryptography, Volume 1: Basic Tools*, Cambridge University Press, 2001.
- Shoup, "Sequences of Games: A Tool for Taming Complexity in Security Proofs", IACR ePrint 2004/332.
- Mitzenmacher and Upfal, *Probability and Computing*, Cambridge University Press, 2005.
- Wagner, "A Generalized Birthday Problem", CRYPTO 2002.
- Wang, Feng, Lai and Yu, "Collisions for Hash Functions MD4, MD5, HAVAL-128 and RIPEMD", IACR ePrint 2004/199.
- Stevens, Bursztein, Karpman, Albertini and Markov, "The First Collision for Full SHA-1", CRYPTO 2017.
- Bhargavan and Leurent, "On the Practical (In-)Security of 64-bit Block Ciphers", ACM CCS 2016.
- NIST FIPS 180-4, *Secure Hash Standard*, 2015.
- NIST FIPS 197, *Advanced Encryption Standard*, 2001.
- NIST SP 800-67 Rev. 2, *Recommendation for the Triple Data Encryption Algorithm Block Cipher*, 2017.
- Rivest, RFC 1321, *The MD5 Message-Digest Algorithm*, 1992.
