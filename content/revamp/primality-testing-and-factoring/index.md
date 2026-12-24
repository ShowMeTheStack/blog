---
title: "Primality Testing and Factoring"
slug: "primality-testing-and-factoring"
date: "2026-12-24"
updated: "2026-12-24"
description: "Why finding large primes is easy and splitting their product is hard: prime density, the Miller-Rabin test and its error bound, how RSA primes are generated, and the factoring algorithms from trial division and Pollard's rho to the number field sieve and Shor's algorithm."
tags: [cryptography, primes, miller-rabin, carmichael-numbers, factoring, pollard-rho, number-field-sieve, key-sizes]
series: "cryptography"
series_order: 8
teaches: [crypto-prime-factorisation, crypto-prime-number-theorem, crypto-miller-rabin, crypto-carmichael-numbers, crypto-prime-generation, crypto-factoring-problem, crypto-trial-division, crypto-pollard-rho, crypto-subexponential-factoring, crypto-rsa-key-sizes]
mentions: [rsa, quadratic-sieve, elliptic-curve-method, pollard-p-minus-1, shor-algorithm, post-quantum-cryptography, birthday-paradox, floyd-cycle-detection]
prerequisites: [finite-fields, euler-fermat-and-the-crt, gcd-and-modular-inverses, modular-arithmetic]
merged_from: []
---

An RSA key starts with two secret primes $p$ and $q$ of about 1024 bits each, and its public part contains their product $n = pq$. The whole system rests on an asymmetry between two computational problems. Finding primes of that size takes a laptop a fraction of a second, but recovering $p$ and $q$ from $n$ is beyond every computer that exists. This chapter explains both sides of that gap. The first half shows how common primes are and how the Miller-Rabin test recognises them. The second half covers the factoring problem and the algorithms that attack it, and explains how their running times set the key sizes that standards recommend.

**Prerequisites:** [modular arithmetic](/modular-arithmetic) and fast exponentiation, [the gcd and Euclid's algorithm](/gcd-and-modular-inverses), and [Euler's function, Fermat's little theorem and the Chinese remainder theorem](/euler-fermat-and-the-crt).

## Primes and unique factorisation {#primes}

Every integer greater than 1 splits into primes in exactly one way. RSA uses this fact without ever saying so: the public modulus $n$ has one secret factorisation, and anyone who finds it holds the private key.

> [!DEFINITION] Prime and composite
> An integer $p > 1$ is **prime** when it has exactly two positive divisors, $1$ and $p$ itself. Any other integer $n > 1$ is **composite**, which means $n = ab$ for some integers with $1 < a, b < n$. The number $1$ is neither.

> [!THEOREM] Fundamental theorem of arithmetic
> Each integer $n > 1$ has a factorisation
> $$n = p_1^{a_1} p_2^{a_2} \cdots p_r^{a_r}, \qquad p_1 < p_2 < \dots < p_r,$$
> with primes $p_i$ and exponents $a_i \ge 1$, and this factorisation is unique.

For example $360 = 2^3 \cdot 3^2 \cdot 5$, and no other product of primes equals 360. Uniqueness is the reason 1 is excluded from the primes: if 1 counted as prime, $360 = 1 \cdot 2^3 \cdot 3^2 \cdot 5$ would be a second factorisation.

There is also no largest prime, which is good news for cryptography, since key generation needs an unlimited supply of them.

> [!PROOF]
> Suppose the primes were a finite list $p_1, p_2, \dots, p_k$. Let $N = p_1 p_2 \cdots p_k + 1$. Dividing $N$ by any $p_i$ leaves remainder 1, so no $p_i$ divides $N$. But $N > 1$ has at least one prime divisor, and that prime is missing from the list, which contradicts the assumption.

A common slip is to claim that $N$ itself must be prime. It need not be: with the first six primes, $2 \cdot 3 \cdot 5 \cdot 7 \cdot 11 \cdot 13 + 1 = 30031 = 59 \cdot 509$. The proof only needs some prime factor of $N$ to be new, and 59 and 509 both are.

## How common primes are {#density}

Key generation picks random numbers of the right size and keeps the first one that is prime. That plan only works if primes are plentiful at 1024 bits, so we need to know how their density falls as numbers grow.

Write $\pi(x)$ for the number of primes up to $x$. Counting by hand gives $\pi(10) = 4$ (the primes 2, 3, 5 and 7), and a sieve gives $\pi(1000) = 168$ and $\pi(10^6) = 78{,}498$.

> [!THEOREM] Prime number theorem
> $$\pi(x) \sim \frac{x}{\ln x},$$
> meaning that the ratio of the two sides tends to 1 as $x$ grows. Hadamard and de la Vallée-Poussin proved it independently in 1896.

The approximation is rough for small $x$ and improves slowly: $1000 / \ln 1000 \approx 145$ against the true 168, and $10^6/\ln 10^6 \approx 72{,}382$ against 78,498. What matters for cryptography is the consequence for density. Near $x$, about one number in $\ln x$ is prime. For a random $k$-bit number, $x \approx 2^k$ and $\ln x = k \ln 2$, so the probability that it is prime is

$$
\Pr[\text{prime}] \approx \frac{1}{k \ln 2} \approx \frac{1}{0.693\,k}.
$$

At $k = 1024$ that is about 1 in 710. No even number above 2 is prime, so a generator only draws odd candidates, which doubles the hit rate to about 1 in 355. The expected number of odd candidates before the first prime is therefore

$$
\frac{k \ln 2}{2} \approx 0.347\,k .
$$

| Bits $k$ | Expected odd candidates |
|---|---|
| 256 | 89 |
| 512 | 177 |
| 1024 | 355 |
| 2048 | 710 |

![A straight line rising from the origin, plotting the expected number of odd candidates against the bit length k from 0 to 2048. Four points are marked and labelled: 89 at 256 bits, 177 at 512 bits, 355 at 1024 bits and 710 at 2048 bits. A note says the line is about 0.347 k.](figures/expected-trials.svg)

*Figure 1. The expected number of odd candidates grows only linearly with the bit length.*

Density falls as numbers grow, but only in proportion to the number of bits. Doubling the key size doubles the number of candidates, and each test takes milliseconds, so a few hundred tests at 1024 bits are cheap. The figures in the table count odd candidates only; a generator that also tried even numbers would need twice as many.

<Quiz id="q1" />

## Square roots of 1 and the shape of n − 1 {#square-roots}

A primality test needs a property that every prime has and that most composites lack. Fermat's little theorem supplies one: for a prime $p$ and any $a$ with $\gcd(a, p) = 1$, $a^{p-1} \equiv 1 \pmod p$. The Miller-Rabin test adds a second fact, about square roots of 1.

**Square roots of 1 modulo a prime.** If $x^2 \equiv 1 \pmod p$, then $p$ divides $x^2 - 1 = (x-1)(x+1)$. A prime that divides a product divides one of the factors, so $x \equiv 1$ or $x \equiv -1 \pmod p$. Modulo 13, for example, the only solutions are 1 and 12.

Composites break this rule. Modulo $221 = 13 \cdot 17$, the Chinese remainder theorem combines $x \equiv \pm 1 \pmod{13}$ with $x \equiv \pm 1 \pmod{17}$ in four ways, and $x^2 \equiv 1 \pmod{221}$ has four solutions: 1, 103, 118 and 220. Finding a square root of 1 other than $\pm 1$ therefore proves that the modulus is composite.

**Splitting off the powers of 2.** For odd $n$, the number $n - 1$ is even, and we write

$$
n - 1 = 2^s d, \qquad d \text{ odd}.
$$

For $n = 221$, $220 = 2^2 \cdot 55$, so $s = 2$ and $d = 55$. Starting from $a^d$ and squaring repeatedly gives the sequence

$$
a^{d},\; a^{2d},\; a^{4d},\; \dots,\; a^{2^s d} = a^{n-1},
$$

in which each term is the square of the one before.

> [!THEOREM] The strong property of primes
> Let $p$ be an odd prime, $p - 1 = 2^s d$ with $d$ odd, and $\gcd(a, p) = 1$. Then either $a^d \equiv 1 \pmod p$, or $a^{2^r d} \equiv -1 \pmod p$ for some $r$ with $0 \le r \le s - 1$.

> [!PROOF]
> By Fermat, the last term $a^{2^s d}$ is 1. If the first term $a^d$ is already 1, we are done. Otherwise look at the first term of the sequence that equals 1. The term just before it is not 1, and its square is 1, so it is a square root of 1 other than 1. Modulo a prime that term must be $-1$, and it is one of $a^{2^r d}$ with $0 \le r \le s - 1$.

## The Miller-Rabin test {#miller-rabin}

The strong property gives a test: compute the sequence for some base $a$ and see whether it has the shape a prime forces. If it does not, $n$ cannot be prime.

> [!DEFINITION] Witness
> Let $n$ be odd with $n - 1 = 2^s d$, $d$ odd. A base $a \in \{2, \dots, n-2\}$ is a **witness** for $n$ if
> $$a^d \not\equiv 1 \pmod n \quad\text{and}\quad a^{2^r d} \not\equiv -1 \pmod n$$
> for every $r$ with $0 \le r \le s - 1$. A base that is not a witness for a composite $n$ is a **strong liar**.

By the theorem, a prime has no witnesses, so a single witness proves that $n$ is composite. The proof is conclusive but gives no factor: the test says that $n$ is composite without saying what it is made of.

The test takes an odd $n > 3$ and a number of rounds $t$, and outputs Composite or Probably Prime. Each round does this:

1. Pick a random base $a$ in $\{2, \dots, n - 2\}$.
2. Compute $x = a^d \bmod n$ by fast exponentiation. If $x = 1$ or $x = n - 1$, the round passes.
3. Otherwise repeat up to $s - 1$ times: set $x = x^2 \bmod n$, and if $x = n - 1$, the round passes.
4. If the round has not passed, $a$ is a witness: return Composite.

If all $t$ rounds pass, return Probably Prime. The squaring loop runs at most $s - 1$ times, because a further squaring would reach $a^{n-1}$, which is 1 for a prime and tells us nothing new. If the loop reaches 1 without passing through $n - 1$, the value before the 1 was a square root of 1 other than $\pm 1$.

![A flowchart of one Miller-Rabin round. From the top: pick a random a between 2 and n minus 2; compute x equals a to the d mod n; a diamond asks whether x is 1 or n minus 1, and the yes branch leads right to a green box saying the round passes. The no branch leads down to a loop box that squares x modulo n, at most s minus 1 times; a second diamond asks whether x equals n minus 1, with yes leading to the same green box. When the loop is used up, an arrow leads down to a red box: a is a witness and n is composite.](figures/mr-round.svg)

*Figure 2. One round of the Miller-Rabin test. Only the bottom exit is a proof; the green exit only means that this base found nothing.*

Here is the test as a short module. The function `squares` returns the $s$ terms $a^d, \dots, a^{2^{s-1}d}$ that a round may inspect, and a base is a witness when the first term is not 1 and none of the terms is $n - 1$. Real code stops at the first $n - 1$; this version computes every term so that it can print them.

```python title="mr.py"
# Miller-Rabin, written for learning; real systems use a vetted library.
import random

def split(n):                          # n - 1 = 2^s * d with d odd
    s, d = 0, n - 1
    while d % 2 == 0:
        s, d = s + 1, d // 2
    return s, d

def squares(a, n):                     # a^d, a^(2d), ..., a^(2^(s-1) d) mod n
    s, d = split(n)
    xs = [pow(a, d, n)]
    for _ in range(s - 1):
        xs.append(xs[-1] * xs[-1] % n)
    return xs

def is_witness(a, n):                  # True: a proves that n is composite
    xs = squares(a, n)
    return xs[0] != 1 and n - 1 not in xs

def probably_prime(n, t=40, rng=None):
    if n < 5 or n % 2 == 0:
        return n in (2, 3)
    rng = rng or random.SystemRandom()
    return not any(is_witness(rng.randrange(2, n - 1), n) for _ in range(t))
```

> [!EXAMPLE] Testing n = 221 by hand
> We have $220 = 2^2 \cdot 55$, so $s = 2$, $d = 55$, and a round makes at most one squaring.
>
> - **Base 174.** Fast exponentiation gives $174^{55} \equiv 47 \pmod{221}$, which is neither 1 nor 220. Squaring once, $47^2 = 2209 = 10 \cdot 221 - 1$, so $47^2 \equiv -1 \equiv 220$. The round passes, and 174 is a strong liar: it lets a composite through.
> - **Base 137.** Here $137^{55} \equiv 188$. Squaring, $188^2 = 35344 = 159 \cdot 221 + 205$, so $188^2 \equiv 205$, which is not 220, and no squarings are left. Base 137 is a witness, and 221 is composite.

The program below repeats the computation and then counts every strong liar for 221.

```python title="mr221.py"
# Miller-Rabin on n = 221 = 13 * 17, one base at a time.
from mr import split, squares, is_witness

n = 221
s, d = split(n)
print(f"{n} - 1 = 2^{s} * {d}")
for a in (174, 137):
    verdict = "witness, composite" if is_witness(a, n) else "liar, probably prime"
    print(f"a = {a}: {squares(a, n)} -> {verdict}")
liars = [a for a in range(2, n - 1) if not is_witness(a, n)]
print(f"liars among the {n - 3} bases 2..{n - 2}: {liars}")
```

```text output-of="mr221"
221 - 1 = 2^2 * 55
a = 174: [47, 220] -> liar, probably prime
a = 137: [188, 205] -> witness, composite
liars among the 218 bases 2..219: [21, 47, 174, 200]
```

Only 4 of the 218 bases lie about 221, so one random round already catches it with probability $214/218 \approx 98\%$. A single base can still be unlucky, which is why the test uses several.

<Quiz id="q2" />

## How many rounds are enough {#rounds}

A round that passes is weak evidence, but rounds with independent random bases multiply. The error bound rests on a theorem that limits how many liars a composite can have.

> [!THEOREM] Error bound (Rabin, 1980)
> If $n$ is an odd prime, every round passes, so the test always outputs Probably Prime. If $n$ is an odd composite, at least $3/4$ of the bases in $\{2, \dots, n-2\}$ are witnesses, so with $t$ rounds of independent random bases
> $$\Pr[\text{Probably Prime} \mid n \text{ composite}] \le 4^{-t}.$$

The bound of $1/4$ is close to tight. A short program built on the module above checks both halves of the theorem for every odd $n$ below 2000. All 301 primes pass every base, and among the 697 odd composites the largest share of liars is 0.2373, for $1891 = 31 \cdot 61$.

<details><summary>Full program: checking the bound for every odd n below 2000</summary>

```python title="census.py"
# For every odd n below 2000: primes have no witnesses, and no odd
# composite has more than a quarter of its bases 2..n-2 lying.
from math import isqrt
from mr import is_witness

def is_prime(n):
    return n > 1 and all(n % p for p in range(2, isqrt(n) + 1))

primes = composites = 0
worst, worst_n = 0.0, 0
for n in range(5, 2000, 2):
    bases = range(2, n - 1)
    share = sum(not is_witness(a, n) for a in bases) / len(bases)
    if is_prime(n):
        primes += 1
        assert share == 1.0                 # every base passes a prime
    else:
        composites += 1
        if share > worst:
            worst, worst_n = share, n
p = next(q for q in range(3, worst_n, 2) if worst_n % q == 0)
print(f"{primes} primes, {composites} odd composites checked")
print(f"largest liar share: {worst:.4f} at n = {worst_n} = {p} * {worst_n // p}")
```

```text output-of="census"
301 primes, 697 odd composites checked
largest liar share: 0.2373 at n = 1891 = 31 * 61
```

</details>

The worst case, 1891, lets almost a quarter of its bases lie, which is why the analysis cannot promise more than a factor of 4 per round.

**Choosing t.** With $t = 64$ rounds the bound is $4^{-64} = 2^{-128}$, which matches a 128-bit security level. That probability is far smaller than the chance of a hardware fault during the computation, such as a cosmic-ray particle flipping a bit in memory, so a larger $t$ would not make the result more reliable in practice. The value 64 is what a worst-case guarantee needs, for instance when a number arrives from someone who may have constructed it to pass.

Key generation is a kinder setting. Its candidates are random, and most random composites have far fewer liars than 1891. Damgård, Landrock and Pomerance computed average-case bounds in 1993: for a random 1024-bit candidate, even 4 rounds push the error below about $2^{-100}$.

The bound $4^{-t}$ holds for random bases. A test with a fixed list of bases can be fooled by a composite built for that list, and in 2018 Albrecht, Massimo, Paterson and Somorovsky found cryptographic libraries that accepted such crafted composites.

> [!DEEPER] Going deeper: proving primality
> "Probably prime" is a bound and not a proof. Primality can be decided with certainty in polynomial time: Agrawal, Kayal and Saxena gave the first such deterministic algorithm in 2002. It is much slower than Miller-Rabin, so key generation uses the probabilistic test, whose error can be made smaller than the rate of hardware faults.

<Quiz id="q3" />

## Why the Fermat test falls short {#fermat-test}

Fermat's little theorem suggests a simpler test: pick $a$ and check whether $a^{n-1} \equiv 1 \pmod n$. If not, $n$ is composite. The trouble is a family of composites that pass this check for every base coprime to $n$.

> [!DEFINITION] Carmichael number
> A composite $n$ is a **Carmichael number** if $a^{n-1} \equiv 1 \pmod n$ for every $a$ with $\gcd(a, n) = 1$.

The smallest is $561 = 3 \cdot 11 \cdot 17$. The Fermat test exposes a Carmichael number only when the random base happens to share a factor with $n$, and for a Carmichael number with large prime factors that almost never happens. There are infinitely many of them, as Alford, Granville and Pomerance proved in 1994, so a test that fails on them cannot be repaired by a finite list of exceptions.

Miller-Rabin has no such blind spot, because the 3/4 bound holds for every odd composite. A second program finds the Carmichael numbers below 3000, which are 561, 1105, 1729, 2465 and 2821, and compares both tests on 561.

<details><summary>Full program: Carmichael numbers against both tests</summary>

```python title="fermat.py"
# The Fermat test against Miller-Rabin on Carmichael numbers.
from math import gcd
from mr import is_witness, squares

def fermat_passes(a, n):
    return pow(a, n - 1, n) == 1

def carmichael(n):                     # composite, yet every coprime base passes
    coprime = [a for a in range(2, n) if gcd(a, n) == 1]
    return len(coprime) < n - 2 and all(fermat_passes(a, n) for a in coprime)

found = [n for n in range(3, 3000, 2) if carmichael(n)]
print("Carmichael numbers below 3000:", found)
n = found[0]
bases = range(2, n - 1)
print(f"n = {n}: Fermat liars {sum(fermat_passes(a, n) for a in bases)}"
      f" of {len(bases)}, Miller-Rabin liars {sum(not is_witness(a, n) for a in bases)}")
print(f"base 2 sequence: {squares(2, n)}")
```

```text output-of="fermat"
Carmichael numbers below 3000: [561, 1105, 1729, 2465, 2821]
n = 561: Fermat liars 318 of 558, Miller-Rabin liars 8
base 2 sequence: [263, 166, 67, 1]
```

</details>

Every base coprime to 561 fools the Fermat test, which is 318 of the 558 candidates. Only 8 bases fool Miller-Rabin. The last line shows why base 2 is a witness: $560 = 2^4 \cdot 35$, and the sequence $2^{35}, 2^{70}, 2^{140}, 2^{280}$ runs 263, 166, 67, 1. It reaches 1 without passing through 560, so $67^2 \equiv 1 \pmod{561}$ with $67 \not\equiv \pm 1$, which a prime modulus cannot have. The Fermat test only looks at the end of this sequence, where $2^{560} \equiv 1$.

> [!DEEPER] Going deeper: Korselt's criterion
> A composite $n$ is a Carmichael number exactly when it is squarefree and $p - 1$ divides $n - 1$ for every prime $p$ dividing $n$. For 561: $2$, $10$ and $16$ all divide $560$. The criterion follows from the Chinese remainder theorem, since $a^{n-1} \equiv 1$ must hold modulo each prime factor, and from the fact that the multiplicative group modulo a prime is cyclic. Every Carmichael number is odd and has at least three prime factors.

<Quiz id="q4" />

## Generating an RSA prime {#generating-primes}

With a test in hand, generating a $k$-bit prime is a loop:

1. Draw $k$ random bits, then set the top bit (so the number really has $k$ bits) and the bottom bit (so it is odd).
2. Divide the candidate by every small prime up to a bound $B$. If one divides it, discard the candidate and draw again.
3. Run Miller-Rabin on the survivors and return the first that passes every round.

Step 2 is a cheap filter in front of an expensive test. A Miller-Rabin round costs a full modular exponentiation, while a division by a small prime costs very little, and most candidates have a small factor. The share of odd numbers that no odd prime up to $B$ divides is

$$
\prod_{3 \le p \le B} \Bigl(1 - \frac{1}{p}\Bigr),
$$

which is about 16.2% for $B = 1000$ and about 8.1% for $B = 10^6$. Screening by the primes up to $10^6$ therefore rejects about 92% of odd candidates before any exponentiation, and cuts the number of Miller-Rabin tests about twelvefold.

The toy generator below makes 200 primes of 512 bits with $B = 1000$. It uses a seeded generator so that its output can be reproduced; real keys need a cryptographically secure source of randomness and a vetted library.

```python title="keygen.py"
# A toy prime generator in the style of RSA key generation, for learning:
# random odd candidates, a screen by small primes, then Miller-Rabin.
import random
from mr import probably_prime

def odd_primes(b):                     # odd primes up to b, by a sieve
    s = bytearray([1]) * (b + 1)
    for i in range(2, int(b ** 0.5) + 1):
        if s[i]:
            s[i * i::i] = bytes(len(range(i * i, b + 1, i)))
    return [p for p in range(3, b + 1) if s[p]]

SMALL, rng = odd_primes(1000), random.Random(2026)   # seeded: same output each run
K, COUNT, tried, tested = 512, 200, 0, 0
for _ in range(COUNT):
    while True:
        n = rng.getrandbits(K) | (1 << (K - 1)) | 1     # top bit set, odd
        tried += 1
        if all(n % p for p in SMALL):
            tested += 1
            if probably_prime(n, 40, rng):
                break
print(f"{COUNT} primes of {K} bits: {tried / COUNT:.1f} candidates each on average")
print(f"the screen by primes below 1000 rejected {1 - tested / tried:.1%} of them")
```

```text output-of="keygen"
200 primes of 512 bits: 180.6 candidates each on average
the screen by primes below 1000 rejected 83.6% of them
```

The average of 180.6 odd candidates per prime is close to the 177 that the prime number theorem predicts, and the measured rejection rate of 83.6% is close to the 83.8% that the product formula gives. Standards such as NIST's FIPS 186-5 add further conditions on RSA primes, for instance a minimum distance between $p$ and $q$, but the core is this loop.

## The factoring problem {#factoring-problem}

Multiplying two 1024-bit primes takes microseconds. Going back is the problem that RSA's security depends on.

> [!DEFINITION] Integer factorisation problem
> Given a composite $n$, output its prime factorisation $n = p_1^{a_1} \cdots p_r^{a_r}$. For RSA the instance is a product $n = pq$ of two primes of the same size.

No classical algorithm is known that factors in time polynomial in the number of digits of $n$, and the problem is believed to be hard. This is an assumption: nobody has proved that a fast algorithm cannot exist. A 2048-bit modulus has 617 decimal digits.

**What else is as hard as factoring.** Several RSA questions turn out to be factoring in disguise.

- **Computing $\varphi(n)$.** For $n = pq$, $\varphi(n) = (p-1)(q-1) = n - (p + q) + 1$. Whoever knows $\varphi(n)$ knows $p + q = n - \varphi(n) + 1$ and $pq = n$, so $p$ and $q$ are the roots of a quadratic. For $n = 8051$ and $\varphi(n) = 7872$, $p + q = 180$, and $x^2 - 180x + 8051 = 0$ has discriminant $180^2 - 4 \cdot 8051 = 196 = 14^2$, so $p = (180 - 14)/2 = 83$ and $q = 97$. Conversely, the factors give $\varphi(n)$ at once, so the two problems are equivalent.
- **Computing the private exponent $d$ from $(n, e)$.** This is also equivalent to factoring, by a randomised argument going back to Miller in 1976 (see the box below).
- **The RSA problem**, recovering $m$ from $c = m^e \bmod n$ without $d$. Factoring solves it, but no reduction in the other direction is known, so for all anyone knows RSA could fall while factoring stays hard.
- **Discrete logarithms**, the basis of Diffie-Hellman, form a separate problem with no known reduction to or from factoring.

> [!DEEPER] Going deeper: factoring n from e and d
> Since $ed \equiv 1 \pmod{\varphi(n)}$, the number $ed - 1$ is a multiple of $\varphi(n)$, so $a^{ed-1} \equiv 1 \pmod n$ for every $a$ coprime to $n$. Write $ed - 1 = 2^t m$ with $m$ odd, and square $a^m$ repeatedly until the value becomes 1. The value just before the 1 is a square root of 1, and for at least half of the bases it is not $\pm 1$; then its gcd with $n$ is a factor, by the reasoning of the [Miller-Rabin section](#square-roots).
>
> Take $n = 8051$, $e = 5$ and $d = 3149$. Then $ed - 1 = 15744 = 2^7 \cdot 123$. For $a = 2$ the sequence starts at $2^{123} \equiv 4066$ and continues 3653, 3902, 1163, 1. Since $1163 \not\equiv \pm 1$, $\gcd(1162, 8051) = 83$ splits $n$.

**Where factoring sits in complexity theory.** Nobody has shown factoring to be NP-hard, and it probably is not. Its decision version ("does $n$ have a factor below $m$?") lies in NP $\cap$ co-NP: a factor below $m$ is a short proof of a yes answer, and the full factorisation, whose primes can be checked in polynomial time, is a short proof of a no answer. If an NP-complete problem were in co-NP, then NP would equal co-NP, which most complexity theorists doubt. RSA's security is therefore a belief supported by about fifty years of failed attempts, which is a different kind of guarantee from a proof.

<Quiz id="q5" />

## Trial division {#trial-division}

The simplest factoring method divides $n$ by $2, 3, 5, 7, \dots$ up to $\lfloor \sqrt n \rfloor$. If $n = ab$ with $a \le b$, then $a \le \sqrt n$, so a composite always has a factor in that range. Each factor found is divided out and the search continues on the smaller cofactor.

Take $n = 1{,}073{,}740{,}467$, whose square root is just under 32,768. The divisor 3 succeeds at once, $n = 3 \cdot 357{,}913{,}489$. Continuing on the cofactor, $357{,}913{,}489 = 229 \cdot 1{,}562{,}941$ and $1{,}562{,}941 = 1009 \cdot 1549$. Since $1011^2$ already exceeds 1549, the last cofactor is prime and

$$
1{,}073{,}740{,}467 = 3 \cdot 229 \cdot 1009 \cdot 1549 .
$$

<details><summary>Full program: trial division with a step count</summary>

```python title="trial.py"
# Trial division, for learning: try divisors d while d * d <= n.
def trial_division(n):
    factors, d, steps = [], 2, 0
    while d * d <= n:
        steps += 1
        while n % d == 0:
            factors.append(d)
            n //= d
        d += 1 if d == 2 else 2            # 2, then odd numbers only
    if n > 1:
        factors.append(n)                  # what is left is prime
    return factors, steps

for n in (1_073_740_467, 32_719 * 32_749, 2 ** 31 - 1):
    factors, steps = trial_division(n)
    shown = " * ".join(map(str, factors))
    print(f"{n:,} = {shown}  ({steps:,} trial divisors)")
```

```text output-of="trial"
1,073,740,467 = 3 * 229 * 1009 * 1549  (505 trial divisors)
1,071,514,531 = 32719 * 32749  (16,360 trial divisors)
2,147,483,647 = 2147483647  (23,170 trial divisors)
```

</details>

The program factors three numbers of about the same size. The first needs 505 trial divisors, the product $32719 \cdot 32749$ needs 16,360, and the prime $2^{31} - 1$ needs 23,170, so the work differs by a factor of more than 40. Small factors are found quickly and shrink the search. The product of two primes of the same size, which is exactly the shape of an RSA modulus, forces the search almost all the way to $\sqrt n$, and a prime goes all the way.

For a $k$-bit number, $\sqrt n \approx 2^{k/2}$, so trial division costs $O(2^{k/2})$ divisions. The cost is exponential in the length of the input: every two extra bits double it. Trial division is the right tool for small factors, up to about $10^6$, and for whole numbers up to about $10^{15}$. Against a 2048-bit modulus it would need about $2^{1023}$ divisions.

## Pollard's rho method {#pollard-rho}

In 1975 John Pollard found a way to locate a factor $p$ in about $\sqrt p$ steps instead of $p$. For an RSA modulus $\sqrt p \approx n^{1/4}$, so the method squares the reach of trial division.

**The idea.** Iterate the map $f(x) = x^2 + c \bmod n$ from a start value $x_0$:

$$
x_{i+1} = x_i^2 + c \bmod n .
$$

Let $p$ be an unknown prime factor of $n$. Reducing the sequence modulo $p$ gives the same recurrence modulo $p$, because $p$ divides $n$. A sequence with only $p$ possible values must eventually repeat, and from the first repeat on it cycles forever. Drawn out, it has a tail leading into a loop, the shape of the Greek letter $\rho$ that gives the method its name. The map behaves roughly like a random function, and by the birthday paradox a random sequence modulo $p$ repeats after about $\sqrt p$ steps.

We cannot see the values modulo $p$, since we do not know $p$. A repeat $x_i \equiv x_j \pmod p$ means that $p$ divides $x_i - x_j$, so $\gcd(|x_i - x_j|, n)$ is divisible by $p$. Unless the two values are also equal modulo the other factors, the gcd is a proper factor of $n$.

![Two rho-shaped diagrams of the sequence x squared plus 1 starting at 2, one for each prime factor of 8051. On the left, modulo 83, a tail of four nodes 2, 5, 26 and 13 leads into a loop of five nodes 4, 17, 41, 22 and 70, which returns to 4. On the right, modulo 97, a tail made of the single value 2 leads into a loop of three nodes 5, 26 and 95, which returns to 5. Labels give the length of each tail and each cycle.](figures/rho-shapes.svg)

*Figure 3. The sequence $x_{i+1} = x_i^2 + 1$ from $x_0 = 2$, reduced modulo the two factors of $8051 = 83 \cdot 97$.*

**Finding the repeat with little memory.** Storing every $x_i$ and comparing all pairs would cost too much memory. Floyd's cycle detection uses two values instead: the tortoise $x$ moves one step per round, the hare $y$ moves two, and each round computes $d = \gcd(|x - y|, n)$. After $i$ rounds the tortoise holds $x_i$ and the hare $x_{2i}$. Once both are inside the cycle the hare gains one position per round, so it catches the tortoise within one lap: $x_i \equiv x_{2i} \pmod p$ for the first $i$ that is at least the tail length and a multiple of the cycle length.

1. Set $x = y = x_0$.
2. Repeat: $x = f(x)$, $y = f(f(y))$, $d = \gcd(|x - y|, n)$, until $d \ne 1$.
3. If $d < n$, return $d$. If $d = n$, both factors repeated at the same time; restart with a different $c$ or $x_0$.

> [!EXAMPLE] Factoring 8051
> Take $f(x) = x^2 + 1$ and $x_0 = 2$.
>
> | Round | $x$ | $y$ | $\lvert x - y \rvert$ | $\gcd$ with 8051 |
> |---|---|---|---|---|
> | 1 | 5 | 26 | 21 | 1 |
> | 2 | 26 | 7474 | 7448 | 1 |
> | 3 | 677 | 871 | 194 | 97 |
>
> So $8051 = 97 \cdot 83$. Figure 3 shows why 97 appears first. Modulo 97 the tail has length 1 and the cycle length 3, so the first $i$ that works is 3. Modulo 83 the tail has length 4 and the cycle length 5, so the collision would come only at $i = 5$.

The program runs the same loop on 8051 and then on three products of two primes of growing size.

```python title="rho.py"
# Pollard's rho with Floyd's tortoise and hare, for learning only.
from math import gcd, isqrt

def rho(n, c=1, x0=2, show=False):
    f = lambda v: (v * v + c) % n
    x = y = x0
    step = 0
    while True:
        x, y, step = f(x), f(f(y)), step + 1    # tortoise one step, hare two
        d = gcd(abs(x - y), n)
        if show:
            print(f"step {step}: x = {x}, y = {y}, gcd({abs(x - y)}, {n}) = {d}")
        if d != 1:
            return d, step                       # d == n: retry with another c

d, _ = rho(8051, show=True)
print(f"8051 = {d} * {8051 // d}")
for p, q in ((10_007, 10_009), (1_000_003, 1_000_033), (10_000_000_019, 10_000_000_033)):
    d, steps = rho(p * q)
    print(f"{p * q:,}: factor {d:,} after {steps:,} steps; sqrt({d:,}) = {isqrt(d):,}")
```

```text output-of="rho"
step 1: x = 5, y = 26, gcd(21, 8051) = 1
step 2: x = 26, y = 7474, gcd(7448, 8051) = 1
step 3: x = 677, y = 871, gcd(194, 8051) = 97
8051 = 97 * 83
100,160,063: factor 10,007 after 40 steps; sqrt(10,007) = 100
1,000,036,000,099: factor 1,000,033 after 478 steps; sqrt(1,000,033) = 1,000
100,000,000,520,000,000,627: factor 10,000,000,033 after 43,478 steps; sqrt(10,000,000,033) = 100,000
```

In each case the number of steps is a little under half of $\sqrt p$ for the factor $p$ that was found, so the work grows with the square root of the factor. Trial division would have needed about 5 billion divisions for the last number, while rho needed fewer than 50,000 rounds. The cost is still exponential, though: for a $k$-bit modulus with two equal factors it is about $2^{k/4}$ steps, which is $2^{512}$ for RSA-2048. Rho is the method of choice for factors up to about $10^{25}$ and no threat to RSA.

<Quiz id="q6" />

## Subexponential algorithms and key sizes {#best-algorithms}

The algorithms that actually threaten RSA are faster than any exponential function of the bit length and slower than any polynomial. Their running times are written in **L-notation**,

$$
\begin{aligned} L_n[a, c] &= \exp\bigl(c\,(\ln n)^{a}\,(\ln \ln n)^{1-a}\bigr),\\ 0 &\le a \le 1 . \end{aligned}
$$

With $a = 0$ this is $(\ln n)^c$, a polynomial in the number of bits. With $a = 1$ it is $n^c$, an exponential. Values of $a$ in between are **subexponential**, and a smaller $a$ means a faster algorithm.

| Method | Running time | Practical reach |
|---|---|---|
| Trial division | $O(n^{1/2})$ | factors up to about $10^{12}$ |
| Pollard rho | $O(n^{1/4})$ expected | factors up to about $10^{25}$ |
| Pollard $p - 1$ | $O(B \log n)$ | factors $p$ with $p - 1$ free of primes above $B$ |
| Elliptic curve method | $L_p[1/2, \sqrt 2]$ | factors up to about $10^{70}$ |
| Quadratic sieve | $L_n[1/2, 1]$ | $n$ up to about 100 digits |
| General number field sieve | $L_n[1/3, 1.923]$ | the largest numbers ever factored |
| Shor (quantum) | $O((\log n)^3)$ | all sizes, on a large quantum computer |

Two rows depend on the size of the factor rather than on $n$. Pollard's $p - 1$ method succeeds when $p - 1$ has only small prime factors, and the elliptic curve method has a cost that depends on $p$. Both are good at finding small or medium factors of a huge number, and neither helps against a modulus built from two random primes of equal size. The general number field sieve (GNFS), developed around 1990 by Pollard, the brothers Arjen and Hendrik Lenstra, Manasse and others, has the smallest exponent, with $c = (64/9)^{1/3} \approx 1.923$. It is the algorithm that sets RSA key sizes.

The figure plots the base-2 logarithm of each cost, which reads as "bits of work", using the formulas with their lower-order terms dropped.

![A chart of bits of work, from 0 to 300, against the modulus size in bits, from 256 to 3072. Two straight lines rise steeply and leave the top of the chart: trial division at k over 2, which reaches 300 bits of work at a 600-bit modulus, and Pollard rho at k over 4, which reaches it at 1200 bits. Two curves stay low and bend: the quadratic sieve reaches about 184 bits at 3072, and the number field sieve about 139. Three dots mark NIST's security levels: 80 at 1024 bits, 112 at 2048 and 128 at 3072, just below the number field sieve curve](figures/cost-curves.svg)

*Figure 4. Exponential lines and subexponential curves. The dots are the security strengths NIST assigns to RSA moduli of those sizes.*

The bare formula gives about $2^{87}$, $2^{117}$ and $2^{139}$ for 1024-, 2048- and 3072-bit moduli. These are rough, since the lower-order terms are dropped, and the strengths that NIST assigns are a little lower. The shape is the important part: doubling the modulus from 1024 to 2048 bits adds about 30 bits of work under GNFS, where it would add 256 under rho.

**Records.** The largest RSA challenge number factored so far is RSA-250, with 250 decimal digits or 829 bits, factored in February 2020 by Boudot, Gaudry, Guillevic, Heninger, Thomé and Zimmermann with GNFS; the computation took about 2700 core-years.

RSA-2048, with its 617 digits, needs an estimated $2^{112}$ operations, which is far beyond classical reach.

**Key sizes.** NIST SP 800-57 lists the key sizes that give each security strength:

| Security strength (bits) | RSA modulus (bits) | Elliptic-curve key (bits) |
|---|---|---|
| 80 (legacy) | 1024 | 160 |
| 112 | 2048 | 224 |
| 128 | 3072 | 256 |
| 192 | 7680 | 384 |
| 256 | 15360 | 512 |

RSA moduli grow much faster than elliptic-curve keys, because factoring has a subexponential algorithm, while the best known attacks on elliptic-curve discrete logarithms take time exponential in the key length. A 256-bit elliptic-curve key matches 3072-bit RSA with a key 12 times shorter. The first row is a warning: 1024-bit RSA, once a common default, gives only about 80 bits of security.

<Quiz id="q7" />

## Factoring on a quantum computer {#shor}

Peter Shor's algorithm of 1994 factors $n$ on a quantum computer in time polynomial in $\log n$, about $O((\log n)^3)$ operations. Only the quantum part is new; the rest is the number theory of this chapter.

Pick a base $a$ coprime to $n$ and consider $f(x) = a^x \bmod n$. This function is periodic, and its period is the order $r$ of $a$, the smallest $r > 0$ with $a^r \equiv 1 \pmod n$. By Euler's theorem and [Lagrange's theorem](/groups-for-cryptography), $r$ divides $\varphi(n)$. If $r$ is even, $a^{r/2}$ is a square root of 1, and if it is not $-1$, the gcd trick from the Miller-Rabin section splits $n$. The quantum computer's only job is to find $r$, which it does with the quantum Fourier transform; classically, finding the period is as hard as factoring.

For $n = 221$ and $a = 2$, the period is $r = 24$ and $2^{12} \equiv 118 \pmod{221}$, one of the square roots of 1 found [earlier](#square-roots). Then $\gcd(117, 221) = 13$ and $\gcd(119, 221) = 17$.

The same period-finding idea, applied to the function $(x, y) \mapsto g^x h^y$, computes discrete logarithms, so it breaks Diffie-Hellman and elliptic-curve cryptography as well. Quantum computers built so far have factored only tiny numbers, but the threat was enough for NIST to publish, in 2024, standards for three post-quantum algorithms: ML-KEM for key establishment (FIPS 203), ML-DSA for signatures (FIPS 204), both based on lattices, and SLH-DSA, a signature scheme based on hash functions (FIPS 205).

> [!DEEPER] Going deeper: how large a quantum computer
> Resource estimates have fallen steadily. In 2025 Craig Gidney estimated that a 2048-bit RSA modulus could be factored in less than a week with fewer than a million noisy qubits, far more than any machine built so far. Data encrypted today under RSA or Diffie-Hellman can be recorded now and decrypted once such a machine exists, which is why the migration to post-quantum algorithms has started before the machines have.

<Quiz id="q8" />

Pollard's rho relied on the birthday paradox to say that a random sequence modulo $p$ repeats after about $\sqrt p$ steps. The next chapter, [probability for cryptographers](/probability-for-cryptographers), derives that bound and the other probability tools that the security definitions of this series rely on.

## Sources {#sources}

- Hadamard, "Sur la distribution des zéros de la fonction ζ(s) et ses conséquences arithmétiques", 1896; de la Vallée-Poussin, "Recherches analytiques sur la théorie des nombres premiers", 1896.
- Miller, "Riemann's Hypothesis and Tests for Primality", *Journal of Computer and System Sciences*, 1976.
- Rabin, "Probabilistic Algorithm for Testing Primality", *Journal of Number Theory*, 1980.
- Damgård, Landrock and Pomerance, "Average Case Error Estimates for the Strong Probable Prime Test", *Mathematics of Computation*, 1993.
- Alford, Granville and Pomerance, "There Are Infinitely Many Carmichael Numbers", *Annals of Mathematics*, 1994.
- Agrawal, Kayal and Saxena, "PRIMES Is in P", *Annals of Mathematics*, 2004.
- Albrecht, Massimo, Paterson and Somorovsky, "Prime and Prejudice: Primality Testing Under Adversarial Conditions", ACM CCS 2018.
- Pollard, "A Monte Carlo Method for Factorization", *BIT*, 1975.
- Lenstra and Lenstra (eds.), *The Development of the Number Field Sieve*, Lecture Notes in Mathematics 1554, 1993.
- Boudot, Gaudry, Guillevic, Heninger, Thomé and Zimmermann, "Factorization of RSA-250", announcement, 2020.
- Lenstra and Verheul, "Selecting Cryptographic Key Sizes", *Journal of Cryptology*, 2001.
- NIST SP 800-57 Part 1 Rev. 5, "Recommendation for Key Management", 2020.
- NIST FIPS 186-5, "Digital Signature Standard", 2023.
- Shor, "Algorithms for Quantum Computation: Discrete Logarithms and Factoring", FOCS 1994.
- NIST FIPS 203, 204 and 205, 2024.
- Gidney, "How to Factor 2048 Bit RSA Integers with Less than a Million Noisy Qubits", 2025.
- Menezes, van Oorschot and Vanstone, *Handbook of Applied Cryptography*, CRC Press, 1996.
