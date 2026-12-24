---
title: "Euler, Fermat and the Chinese Remainder Theorem"
slug: "euler-fermat-and-the-crt"
date: "2026-12-24"
updated: "2026-12-24"
description: "Euler's totient function, Fermat's little theorem and the Fermat primality test, Euler's theorem and the reason RSA decrypts correctly, then the Chinese remainder theorem and its uses in fast RSA decryption, in secret sharing and in a fault attack that factors the modulus."
tags: [cryptography, euler-totient, fermat-little-theorem, carmichael-numbers, euler-theorem, rsa, chinese-remainder-theorem, rsa-crt]
series: "cryptography"
series_order: 6
teaches: [crypto-euler-totient, crypto-fermat-little-theorem, crypto-fermat-test-and-carmichael-numbers, crypto-euler-theorem, crypto-rsa-correctness, crypto-carmichael-lambda, crypto-chinese-remainder-theorem, crypto-rsa-crt, crypto-crt-unit-groups]
mentions: [miller-rabin, diffie-hellman, garner-recombination, crt-secret-sharing, residue-number-system, bellcore-fault-attack, pkcs1]
prerequisites: [groups-for-cryptography]
merged_from: []
---

RSA encrypts a message $m$ by computing $c = m^e \bmod n$ and decrypts by computing $c^d \bmod n$. For that to work, raising to the power $e$ and then to the power $d$ must give back exactly the number you started with, for every message. Nothing in the [arithmetic of remainders](/modular-arithmetic) or in the definition of a [group](/groups-for-cryptography) makes this obvious. The reason is a theorem of Euler, which grows out of an older one of Fermat, and both rest on one quantity: how many numbers modulo $n$ have an inverse.

After that, the chapter takes up the Chinese remainder theorem (CRT), which says that arithmetic modulo $n = pq$ is the same as arithmetic modulo $p$ and modulo $q$ carried out side by side. Real RSA implementations use this to decrypt about four times faster, and the same splitting explains why a single hardware fault during decryption can give away the secret primes.

## Counting the units: Euler's totient function {#totient}

The [previous chapter](/groups-for-cryptography) showed that the invertible elements modulo $n$, the **units**, form a group under multiplication, and the [chapter on inverses](/gcd-and-modular-inverses) showed that $a$ is a unit exactly when $\gcd(a, n) = 1$. The size of that group appears in every theorem below, so it gets a name.

> [!DEFINITION] Euler's totient function
> For a positive integer $n$, $\varphi(n)$ is the number of integers $a$ with $1 \le a \le n$ and $\gcd(a, n) = 1$. Equivalently, $\varphi(n) = |(\mathbb{Z}/n\mathbb{Z})^*|$, the number of units modulo $n$.

Small cases can be counted by hand. Modulo 12 the units are 1, 5, 7 and 11, so $\varphi(12) = 4$. Modulo 15 they are 1, 2, 4, 7, 8, 11, 13 and 14, so $\varphi(15) = 8$. Figure 1 shades them.

![Two grids of numbered cells. The first holds 1 to 12 in two rows of six; the cells 1, 5, 7 and 11 are shaded, and the line below reads phi of 12 equals 12 times (1 minus 1/2) times (1 minus 1/3), which is 4. The second holds 1 to 15 in three rows of five; the cells 1, 2, 4, 7, 8, 11, 13 and 14 are shaded, and the line below reads phi of 15 equals 15 times (1 minus 1/3) times (1 minus 1/5), which is 8. A legend says that shaded cells are coprime to n.](figures/totient-grids.svg)

*Figure 1. The units modulo 12 and modulo 15, shaded. Each prime factor of n removes its own fraction of the cells.*

For a prime $p$ every number from 1 to $p - 1$ is coprime to $p$, so $\varphi(p) = p - 1$, and $\varphi(7) = 6$. For a prime power $p^k$ the only numbers that share a factor with $p^k$ are the multiples of $p$, and there are $p^{k-1}$ of them among $1, \dots, p^k$. For composite numbers in general one more rule is needed.

> [!THEOREM] Computing the totient
> 1. $\varphi(p^k) = p^k - p^{k-1} = p^{k-1}(p - 1)$ for a prime $p$ and $k \ge 1$.
> 2. If $\gcd(m, n) = 1$, then $\varphi(mn) = \varphi(m)\,\varphi(n)$.
> 3. Consequently, for every $n > 1$,
>
> $$\varphi(n) = n \prod_{p \mid n} \left(1 - \frac{1}{p}\right),$$
>
> where the product runs over the distinct primes dividing $n$.

The first rule was just counted. The second is the hard one, and the [section on units under the CRT](#crt-units) proves it. The third follows by writing $n$ as a product of prime powers, which are pairwise coprime, and applying the first two rules. Read the product as a sieve: of the $n$ numbers, a fraction $1/p$ are multiples of $p$, and removing them leaves the fraction $1 - 1/p$. So

$$
\begin{aligned}
\varphi(12) &= 12 \cdot \tfrac{1}{2} \cdot \tfrac{2}{3} = 4,\\
\varphi(15) &= 15 \cdot \tfrac{2}{3} \cdot \tfrac{4}{5} = 8,\\
\varphi(100) &= 100 \cdot \tfrac{1}{2} \cdot \tfrac{4}{5} = 40.
\end{aligned}
$$

The coprimality condition in rule 2 matters. Since $\varphi(2) = 1$, the product $\varphi(2)\varphi(2)$ is 1, but $\varphi(4) = 2$; the rule fails because 2 and 2 share a factor.

**The divisor sum.** Adding $\varphi(d)$ over all divisors $d$ of $n$ gives $n$ back. For $n = 12$,

$$\varphi(1) + \varphi(2) + \varphi(3) + \varphi(4) + \varphi(6) + \varphi(12) = 1 + 1 + 2 + 2 + 2 + 4 = 12.$$

The reason is a sorting argument. Put each $a$ in $\{1, \dots, n\}$ into a bin according to $g = \gcd(a, n)$. Writing $a = g b$, the condition $\gcd(a, n) = g$ says exactly that $\gcd(b, n/g) = 1$ with $1 \le b \le n/g$, so the bin for $g$ holds $\varphi(n/g)$ numbers. Every number lands in exactly one bin, and as $g$ runs over the divisors of $n$ so does $n/g$.

The program below checks the product formula against direct counting and the divisor sum for every $n$ up to 1000. Like every program in this chapter it is a toy for learning; real systems use a vetted cryptographic library.

<details><summary>Full program: the totient formula against counting</summary>

```python title="totient.py"
from math import gcd, prod


def prime_factors(n):
    """The distinct primes dividing n, by trial division."""
    ps, f = [], 2
    while f * f <= n:
        if n % f == 0:
            ps.append(f)
            while n % f == 0:
                n //= f
        f += 1
    return ps + [n] if n > 1 else ps


def phi(n):
    """Euler's totient from n times the product of (1 - 1/p)."""
    ps = prime_factors(n)
    return n // prod(ps) * prod(p - 1 for p in ps)


for n in range(1, 1001):            # the formula against plain counting, and the divisor sum
    assert phi(n) == sum(1 for a in range(1, n + 1) if gcd(a, n) == 1)
    assert sum(phi(d) for d in range(1, n + 1) if n % d == 0) == n
print("formula and divisor sum hold for n = 1..1000")
for n in [7, 12, 15, 100, 3233]:
    print(f"phi({n}) = {phi(n)}")
```

```text output-of="totient"
formula and divisor sum hold for n = 1..1000
phi(7) = 6
phi(12) = 4
phi(15) = 8
phi(100) = 40
phi(3233) = 3120
```

</details>

<Quiz id="q1" />

## The totient of an RSA modulus {#rsa-totient}

An RSA modulus is a product $n = pq$ of two distinct primes. They are coprime, so rule 2 gives

$$\varphi(n) = (p - 1)(q - 1).$$

The last line of the program's output is the standard toy example, $n = 3233 = 61 \cdot 53$, with $\varphi(n) = 60 \cdot 52 = 3120$. Whoever knows $p$ and $q$ computes $\varphi(n)$ at once. The reverse is just as easy, which is why $\varphi(n)$ must stay as secret as the primes. Multiplying out,

$$\varphi(n) = pq - (p + q) + 1, \qquad\text{so}\qquad p + q = n - \varphi(n) + 1.$$

Knowing the sum $p + q$ and the product $pq = n$, the primes are the two roots of $t^2 - (p + q)\,t + n = 0$. For the toy modulus, $p + q = 3233 - 3120 + 1 = 114$, the discriminant is $114^2 - 4 \cdot 3233 = 12996 - 12932 = 64$, its square root is 8, and the roots are $(114 + 8)/2 = 61$ and $(114 - 8)/2 = 53$. The same few lines factor a modulus of any size.

<details><summary>Full program: factoring n from its totient</summary>

```python title="recover.py"
from math import isqrt


def factor_from_phi(n, phi):
    """Given n = pq and phi(n), solve t^2 - (p + q)t + n = 0."""
    s = n - phi + 1                       # p + q
    disc = s * s - 4 * n                  # (p - q)^2
    r = isqrt(disc)
    assert r * r == disc
    return (s + r) // 2, (s - r) // 2


print(factor_from_phi(3233, 3120))
p, q = 2**127 - 1, 2**89 - 1              # two known (Mersenne) primes
n, phi = p * q, (p - 1) * (q - 1)
print(f"n has {len(str(n))} digits")
print("factors recovered:", factor_from_phi(n, phi) == (p, q))
```

```text output-of="recover"
(61, 53)
n has 66 digits
factors recovered: True
```

</details>

For a real 2048-bit modulus, $p$ and $q$ have 1024 bits each. The numbers modulo $n$ that are not units are the multiples of $p$ or $q$, and there are $n - \varphi(n) = p + q - 1$ of them, fewer than $2^{1025}$, among more than $2^{2047}$ residues. A residue picked at random fails to be a unit with probability below $2^{-1022}$, so in practice every message is invertible. Stumbling on one that is not would reveal a factor through a single gcd.

<Quiz id="q2" />

## Orders of units and Lagrange's theorem {#orders}

The **order** of a unit $a$ is the smallest $k \ge 1$ with $a^k \equiv 1 \pmod n$. [Lagrange's theorem](/groups-for-cryptography) says that the order of every element divides the size of the group. Modulo $n$ the group has $\varphi(n)$ elements, so every order divides $\varphi(n)$, and that single fact carries the rest of this chapter.

Take $n = 15$, where $\varphi(15) = 8$, so the possible orders are 1, 2, 4 and 8. Squaring the units sorts them quickly: $4^2 = 16$, $11^2 = 121$ and $14^2 = 196$ are all $\equiv 1$, so 4, 11 and 14 have order 2. The powers of 2 run $2, 4, 8, 16 \equiv 1$, so 2 has order 4, and so do 7, 8 and 13.

![Three rows of circled numbers labelled by order. Order 1 holds 1; order 2 holds 4, 11 and 14; order 4 holds 2, 7, 8 and 13. Below, a cycle of four nodes: 2, then 4, then 8, then 1, each arrow labelled times 2, with an arrow from 1 back to 2. A note at the bottom says no unit has order 8, so the group of units modulo 15 is not cyclic.](figures/orders15.svg)

*Figure 2. The eight units modulo 15 sorted by order. The powers of 2 cycle through four of them and return to 1.*

No unit has order 8, so no single element generates the whole group, and $(\mathbb{Z}/15\mathbb{Z})^*$ is **not cyclic**. Modulo a prime the opposite holds: $(\mathbb{Z}/p\mathbb{Z})^*$ is always cyclic, with generators of order $p - 1$, a standard result about finite fields. Cryptosystems that need a generator, such as Diffie-Hellman, therefore work modulo a prime, while RSA, working modulo $pq$, must manage without one.

## Fermat's little theorem {#fermat}

Fermat stated the following theorem in 1640, in a letter, without a proof. With Lagrange's theorem the proof takes two lines.

> [!THEOREM] Fermat's little theorem
> Let $p$ be a prime. If $p \nmid a$, then
>
> $$a^{p-1} \equiv 1 \pmod p.$$
>
> Equivalently, $a^p \equiv a \pmod p$ for every integer $a$.

> [!PROOF]
> If $p \nmid a$, then $a$ is a unit modulo $p$, in a group of $p - 1$ elements. Its order $k$ divides $p - 1$ by Lagrange's theorem, so $a^{p-1} = (a^k)^{(p-1)/k} \equiv 1$. Multiplying by $a$ gives $a^p \equiv a$. If $p \mid a$, both sides of $a^p \equiv a$ are 0 modulo $p$, so the second form holds for every $a$.

The first form needs $p \nmid a$: with $p = 7$ and $a = 14$ the power $14^6$ is 0 modulo 7. For $p = 7$ and $a = 3$ the theorem predicts $3^6 \equiv 1$, and indeed $3^2 = 9 \equiv 2$, $3^3 \equiv 2 \cdot 3 = 6$, and $3^6 = (3^3)^2 \equiv 36 \equiv 1$. The table lists the powers of every unit modulo 7.

| $a$ | $a^2$ | $a^3$ | $a^6$ | order |
|---|---|---|---|---|
| 1 | 1 | 1 | 1 | 1 |
| 2 | 4 | 1 | 1 | 3 |
| 3 | 2 | 6 | 1 | 6 |
| 4 | 2 | 1 | 1 | 3 |
| 5 | 4 | 6 | 1 | 6 |
| 6 | 1 | 6 | 1 | 2 |

The column for $a^6$ is all ones, as Fermat says, and every order divides 6. The two elements of order 6, namely 3 and 5, are the generators.

**Exponents live modulo $p - 1$.** Because $g^{p-1} \equiv 1$, the powers of $g$ repeat with period $p - 1$, so an exponent can be reduced modulo $p - 1$ without changing the result. A discrete logarithm, the $x$ with $g^x \equiv h$, therefore needs to be sought only in $\{0, 1, \dots, p - 2\}$, and it exists whenever $h$ lies in the subgroup generated by $g$. Diffie-Hellman key exchange usually works in a subgroup of prime order $q$. With $p = 23$, the element 2 has order 11, since $2^{11} = 2048 = 89 \cdot 23 + 1$. Its exponents matter only modulo 11, so $2^{25} \equiv 2^3 = 8 \pmod{23}$, and secret exponents are drawn from $\{1, \dots, 10\}$. Here $q = (p - 1)/2$, as it is for a safe prime $p = 2q + 1$.

## The Fermat test and Carmichael numbers {#fermat-test}

Read backwards, Fermat's theorem is a test for compositeness. If some $a$ coprime to $n$ has $a^{n-1} \not\equiv 1 \pmod n$, then $n$ cannot be prime. One modular exponentiation, cheap even for numbers of thousands of bits, can prove that $n$ is composite without finding a single factor of it.

The converse fails. Take $n = 91 = 7 \cdot 13$: base 2 gives $2^{90} \equiv 64$, which proves 91 composite, but base 3 gives $3^{90} \equiv 1$, because $3^6 = 729 = 8 \cdot 91 + 1$. A composite number that passes for base $a$ is a **Fermat pseudoprime** to base $a$. Trying several bases looks like a cure, but some composites pass for every base coprime to them.

> [!DEFINITION] Carmichael number
> A composite $n$ is a Carmichael number if $a^{n-1} \equiv 1 \pmod n$ for every $a$ with $\gcd(a, n) = 1$.

The smallest is $561 = 3 \cdot 11 \cdot 17$. The CRT shows why it passes. Here $n - 1 = 560$ is a multiple of $3 - 1 = 2$, of $11 - 1 = 10$ and of $17 - 1 = 16$, since $560 = 280 \cdot 2 = 56 \cdot 10 = 35 \cdot 16$. For $a$ coprime to 561, Fermat modulo each prime gives $a^{560} \equiv 1$ modulo 3, 11 and 17, and a number that is 1 modulo three pairwise coprime moduli is 1 modulo their product. **Korselt's criterion** turns this into an exact test: $n$ is a Carmichael number if and only if $n$ is composite, squarefree, and $(p - 1) \mid (n - 1)$ for every prime $p$ dividing $n$.

```python title="fermat.py"
from math import gcd


def factor(n):
    """Prime factors of n with multiplicity, by trial division."""
    fs, f = [], 2
    while f * f <= n:
        while n % f == 0:
            fs.append(f)
            n //= f
        f += 1
    return fs + [n] if n > 1 else fs


def fools_every_base(n):
    """True for a composite n with a^(n-1) = 1 mod n for every a coprime to n."""
    return len(factor(n)) > 1 and all(pow(a, n - 1, n) == 1 for a in range(2, n) if gcd(a, n) == 1)


def korselt(n):
    fs = factor(n)
    return len(fs) > 1 and len(set(fs)) == len(fs) and all((n - 1) % (p - 1) == 0 for p in fs)


print("91: base 2 gives", pow(2, 90, 91), " base 3 gives", pow(3, 90, 91))
found = [n for n in range(3, 10000) if fools_every_base(n)]
assert found == [n for n in range(3, 10000) if korselt(n)]
print("Carmichael numbers below 10000:", found)
print("561 =", " * ".join(map(str, factor(561))))
```

```text output-of="fermat"
91: base 2 gives 64  base 3 gives 1
Carmichael numbers below 10000: [561, 1105, 1729, 2465, 2821, 6601, 8911]
561 = 3 * 11 * 17
```

The program finds the Carmichael numbers below 10000 by brute force and confirms that Korselt's criterion picks out the same seven. There are infinitely many of them, so a key generator that trusts the Fermat test can accept a composite "prime" and produce a breakable key. The standard remedy is the Miller-Rabin test, which a later chapter develops; it adds a square-root check, and every composite fails it for most bases.

<Quiz id="q3" />

## Euler's theorem {#euler}

Fermat's theorem concerns a prime modulus. Euler's theorem replaces $p - 1$ by the size of the unit group and works for every modulus.

> [!THEOREM] Euler's theorem
> If $\gcd(a, n) = 1$, then
>
> $$a^{\varphi(n)} \equiv 1 \pmod n.$$

The proof is the one for Fermat with a different group size: $a$ is a unit, its order divides $\varphi(n)$, and so $a^{\varphi(n)} \equiv 1$. For a prime $n = p$ it is Fermat's theorem, since $\varphi(p) = p - 1$. For $n = 15$ and $a = 7$, $\varphi(15) = 8$ and $7^2 = 49 \equiv 4$, $7^4 \equiv 16 \equiv 1$, so $7^8 \equiv 1$ as well. The order of 7 is 4, and Euler's exponent 8 is a multiple of it.

**Inverses by exponentiation.** Euler's theorem rewrites as $a \cdot a^{\varphi(n) - 1} \equiv 1$, so

$$a^{-1} \equiv a^{\varphi(n) - 1} \pmod n.$$

For $7^{-1} \bmod 13$ the exponent is $\varphi(13) - 1 = 11$. Square-and-multiply needs $7^2 = 49 \equiv 10$, $7^4 \equiv 100 \equiv 9$ and $7^8 \equiv 81 \equiv 3$, and then $7^{11} = 7^8 \cdot 7^2 \cdot 7 \equiv 3 \cdot 10 \cdot 7 = 210 = 16 \cdot 13 + 2 \equiv 2$. Indeed $7 \cdot 2 = 14 \equiv 1$, the same answer the extended Euclidean algorithm gives.

Software still uses Euclid. For a $k$-bit modulus the exponentiation costs on the order of $k^3$ bit operations and needs $\varphi(n)$, which may be unknown, while the extended Euclidean algorithm costs on the order of $k^2$ and needs only $a$ and $n$. The exponent form earns its place in hardware: a circuit that already exponentiates can invert with no extra logic, and for a prime modulus the exponent $p - 2$ is public and fixed, so the sequence of operations does not depend on the secret being inverted.

<Quiz id="q4" />

## Why RSA decrypts correctly {#rsa}

RSA key generation picks distinct primes $p$ and $q$, sets $n = pq$ and $\varphi(n) = (p - 1)(q - 1)$, chooses a public exponent $e$ coprime to $\varphi(n)$, and computes $d \equiv e^{-1} \pmod{\varphi(n)}$. Anyone may know $(n, e)$, the public key, while the owner keeps $(n, d)$, the private key. The 1978 paper of Rivest, Shamir and Adleman that introduced the system proves its correctness exactly as below.

Because $ed \equiv 1 \pmod{\varphi(n)}$, there is an integer $j$ with $ed = 1 + j\,\varphi(n)$. For a message $m$ coprime to $n$, Euler's theorem collapses the decryption:

$$m^{ed} = m \cdot \bigl(m^{\varphi(n)}\bigr)^{j} \equiv m \cdot 1^{j} = m \pmod n.$$

A message that shares a factor with $n$ needs one more step, because Euler's theorem does not apply to it. Work modulo $p$ and modulo $q$ separately. If $p \mid m$, both $m^{ed}$ and $m$ are 0 modulo $p$. If $p \nmid m$, Fermat gives $m^{p-1} \equiv 1$, and since $ed = 1 + j(q - 1)(p - 1)$, $m^{ed} \equiv m \pmod p$. Either way $p$ divides $m^{ed} - m$, and by the same argument so does $q$. Two distinct primes that both divide a number have their product dividing it too, so $m^{ed} \equiv m \pmod n$ for every $m$. That last step is the simplest case of the Chinese remainder theorem.

**The toy key.** With $p = 61$ and $q = 53$, $n = 3233$ and $\varphi(n) = 3120$. Take $e = 17$. Then $d = 2753$, because $17 \cdot 2753 = 46801 = 15 \cdot 3120 + 1$. To encrypt $m = 65$, [square-and-multiply](/modular-arithmetic#modexp) uses $17 = 16 + 1$:

$$
\begin{aligned}
65^2 &= 4225 \equiv 992,\\
65^4 &\equiv 992^2 = 984064 \equiv 1232,\\
65^8 &\equiv 1232^2 = 1517824 \equiv 1547,\\
65^{16} &\equiv 1547^2 = 2393209 \equiv 789,\\
65^{17} &\equiv 789 \cdot 65 = 51285 \equiv 2790,
\end{aligned}
$$

all modulo 3233. The ciphertext is $c = 2790$, and $2790^{2753} \bmod 3233$ returns 65. The program repeats the computation and then checks all 3233 possible messages, including the 113 that share a factor with $n$.

```python title="toyrsa.py"
from math import gcd, lcm

p, q, e = 61, 53, 17                      # a toy key, for learning only
n, phi = p * q, (p - 1) * (q - 1)
d = pow(e, -1, phi)
print(f"n = {n}, phi = {phi}, d = {d}, e*d = {e * d}")

m, x = 65, 65
for i in range(1, 5):                     # the squarings of square-and-multiply
    x = x * x % n
    print(f"65^{2**i} mod n = {x}")
c = x * m % n
print("ciphertext", c, " decrypts to", pow(c, d, n))

ok = all(pow(pow(m, e, n), d, n) == m for m in range(n))
shared = sum(1 for m in range(n) if gcd(m, n) > 1)
print(f"all {n} messages decrypt: {ok} ({shared} of them share a factor with n)")

d_lam = pow(e, -1, lcm(p - 1, q - 1))
ok = all(pow(pow(m, e, n), d_lam, n) == m for m in range(n))
print(f"lambda = {lcm(p - 1, q - 1)}, smaller d = {d_lam}, all decrypt: {ok}")
```

```text output-of="toyrsa"
n = 3233, phi = 3120, d = 2753, e*d = 46801
65^2 mod n = 992
65^4 mod n = 1232
65^8 mod n = 1547
65^16 mod n = 789
ciphertext 2790  decrypts to 65
all 3233 messages decrypt: True (113 of them share a factor with n)
lambda = 780, smaller d = 413, all decrypt: True
```

Security rests on the step only the key owner can take. The usual way to compute $d$ is through $\varphi(n)$, and the [section on the totient of an RSA modulus](#rsa-totient) showed that $\varphi(n)$ yields the factors, so $\varphi(n)$ must stay as secret as $p$ and $q$.

## The Carmichael function {#lambda}

The last line of the output shows a smaller private exponent that works just as well. Euler's exponent $\varphi(n)$ is one exponent that sends every unit to 1, but it need not be the smallest.

> [!DEFINITION] Carmichael function
> $\lambda(n)$ is the smallest $m > 0$ with $a^m \equiv 1 \pmod n$ for every $a$ coprime to $n$.

Every order divides $\lambda(n)$, and $\lambda(n)$ divides $\varphi(n)$. Modulo 15 the largest order is 4, so $\lambda(15) = 4$ while $\varphi(15) = 8$. For an RSA modulus,

$$\lambda(pq) = \operatorname{lcm}(p - 1,\, q - 1) = \frac{(p - 1)(q - 1)}{\gcd(p - 1,\, q - 1)}.$$

Both $p - 1$ and $q - 1$ are even, so $\lambda(n)$ is at most half of $\varphi(n)$, and for random primes it is usually about that size. For the toy key, $\operatorname{lcm}(60, 52) = 780$, a quarter of 3120 because $\gcd(60, 52) = 4$. Any $d$ with $ed \equiv 1 \pmod{\lambda(n)}$ decrypts correctly, by the argument of the previous section with $\lambda$ in place of $\varphi$, and here $17^{-1} \bmod 780 = 413$ instead of 2753. The RSA standard PKCS #1 v2.2 defines the private exponent through $\lambda(n)$ for that reason; a shorter $d$ means slightly faster decryption.

## The Chinese remainder theorem {#crt}

A Chinese arithmetic manual from about the third century, the *Sunzi Suanjing*, poses a puzzle: a number of objects leaves remainder 2 when counted in threes, remainder 3 when counted in fives and remainder 2 when counted in sevens; how many are there? The answer it gives is 23, and its method is the theorem named after it. The author, Master Sun, is a different person from the general who wrote *The Art of War*.

The theorem matters to cryptography in three ways. It speeds up the RSA private-key operation by a factor of about four. It underlies a simple secret-sharing scheme. And it exposes the structure of $\mathbb{Z}/n\mathbb{Z}$ for composite $n$, which is how the facts about units in this chapter are proved. Residue number systems in hardware, multimodular algorithms for big integers and some lattice-based post-quantum schemes use it as well.

> [!THEOREM] Chinese remainder theorem
> Suppose the moduli $n_1, \dots, n_k$ are pairwise coprime, and put $N = n_1 n_2 \cdots n_k$. For any integers $a_1, \dots, a_k$ the system
>
> $$x \equiv a_i \pmod{n_i}, \qquad i = 1, \dots, k,$$
>
> has a solution, and any two solutions are congruent modulo $N$. Equivalently, the map
>
> $$\psi(x) = (x \bmod n_1, \dots, x \bmod n_k)$$
>
> is a ring isomorphism $\mathbb{Z}/N\mathbb{Z} \to \mathbb{Z}/n_1\mathbb{Z} \times \cdots \times \mathbb{Z}/n_k\mathbb{Z}$.

"Ring isomorphism" means more than a matching of elements. Adding or multiplying numbers modulo $N$ gives the same result as adding or multiplying their residues in each coordinate. Figure 3 draws the case $15 = 3 \cdot 5$: every $x$ from 0 to 14 sits in the row given by $x \bmod 3$ and the column given by $x \bmod 5$, and every cell is filled exactly once. For instance 8 sits in row 2, column 3.

![A grid with three rows labelled x mod 3 equals 0, 1, 2 and five columns labelled x mod 5 equals 0 to 4. Row 0 holds 0, 6, 12, 3, 9; row 1 holds 10, 1, 7, 13, 4; row 2 holds 5, 11, 2, 8, 14. The cell holding 8, in row 2 and column 3, is highlighted, and the note below reads 8 corresponds to the pair (2, 3).](figures/crt-grid.svg)

*Figure 3. The numbers modulo 15 placed by their remainders modulo 3 and modulo 5. Each pair of remainders occurs exactly once.*

> [!PROOF]
> Take $k = 2$. The map is **injective**: if $\psi(x) = \psi(y)$, then $n_1 \mid x - y$ and $n_2 \mid x - y$; since $\gcd(n_1, n_2) = 1$, also $n_1 n_2 \mid x - y$, so $x \equiv y \pmod N$. The two sets have the same size, $n_1 n_2$, so an injective map from one to the other is also **surjective**: every pair of residues is reached. Sums and products are preserved because reduction modulo $n_i$ respects them in each coordinate. For $k$ moduli, apply the case $k = 2$ to $n_1 \cdots n_{k-1}$ and $n_k$, which are coprime, and use induction.

## Solving a system of congruences {#crt-solve}

The proof counts but does not construct. The construction builds, for each modulus, a number that is 1 modulo $n_i$ and 0 modulo all the others:

1. Let $N_i = N / n_i$, the product of the other moduli. Then $N_i \equiv 0 \pmod{n_j}$ for every $j \ne i$.
2. Let $M_i = N_i^{-1} \bmod n_i$, computed with the extended Euclidean algorithm. It exists because $\gcd(N_i, n_i) = 1$.
3. Then $N_i M_i$ is $\equiv 1 \pmod{n_i}$ and $\equiv 0$ modulo the rest, so

$$x = \sum_{i} a_i N_i M_i \bmod N$$

has remainder $a_i$ modulo each $n_i$.

For Master Sun's puzzle, $N = 105$. With $n_1 = 3$, $N_1 = 35 \equiv 2 \pmod 3$ and $M_1 = 2$, since $2 \cdot 2 = 4 \equiv 1$. With $n_2 = 5$, $N_2 = 21 \equiv 1$, so $M_2 = 1$. With $n_3 = 7$, $N_3 = 15 \equiv 1$, so $M_3 = 1$. Then

$$x = 2 \cdot 35 \cdot 2 + 3 \cdot 21 \cdot 1 + 2 \cdot 15 \cdot 1 = 140 + 63 + 30 = 233 \equiv 23 \pmod{105}.$$

Checking: $23 = 7 \cdot 3 + 2 = 4 \cdot 5 + 3 = 3 \cdot 7 + 2$. The program prints the same steps and compares the answer with a search through all 105 residues.

<details><summary>Full program: the CRT construction</summary>

```python title="crt.py"
from math import prod


def crt(residues, moduli):
    """The x mod N with x = a_i mod n_i, for pairwise coprime n_i."""
    N = prod(moduli)
    x = 0
    for a, n in zip(residues, moduli):
        Ni = N // n
        Mi = pow(Ni, -1, n)               # exists because gcd(Ni, n) = 1
        print(f"  n = {n}: N_i = {Ni}, M_i = {Mi}, term = {a * Ni * Mi}")
        x += a * Ni * Mi
    print(f"  sum = {x}, N = {N}")
    return x % N


x = crt([2, 3, 2], [3, 5, 7])
print("x =", x)
assert x == next(y for y in range(105) if (y % 3, y % 5, y % 7) == (2, 3, 2))
```

```text output-of="crt"
  n = 3: N_i = 35, M_i = 2, term = 140
  n = 5: N_i = 21, M_i = 1, term = 63
  n = 7: N_i = 15, M_i = 1, term = 30
  sum = 233, N = 105
x = 23
```

</details>

The moduli must be pairwise coprime. The system $x \equiv 1 \pmod 4$, $x \equiv 2 \pmod 6$ has no solution, since the first makes $x$ odd and the second makes it even, and with $\gcd(N_i, n_i) > 1$ the inverse $M_i$ does not exist.

<Quiz id="q5" />

## Units under the CRT {#crt-units}

A residue $x$ is a unit modulo $N$ exactly when each coordinate $x \bmod n_i$ is a unit modulo $n_i$, since an inverse can be built coordinate by coordinate and glued back with the CRT. So the isomorphism restricts to the unit groups:

$$(\mathbb{Z}/N\mathbb{Z})^* \cong (\mathbb{Z}/n_1\mathbb{Z})^* \times \cdots \times (\mathbb{Z}/n_k\mathbb{Z})^*.$$

Counting both sides proves the rule promised in the [totient section](#totient): $\varphi(mn) = \varphi(m)\varphi(n)$ for coprime $m$ and $n$. For 15 the right side has $2 \cdot 4 = 8$ elements.

The same view explains Figure 2. Modulo 3 the units form a cyclic group of order 2, and modulo 5 a cyclic group of order 4, so $(\mathbb{Z}/15\mathbb{Z})^* \cong C_2 \times C_4$. A pair $(a, b)$ returns to $(1, 1)$ when both coordinates do, so its order is the lcm of the two orders, at most $\operatorname{lcm}(2, 4) = 4$. No element reaches order 8, and the group is not cyclic. In general the largest order is $\lambda(N)$, the lcm of the $\lambda(n_i)$.

For an RSA modulus, $(\mathbb{Z}/n\mathbb{Z})^* \cong C_{p-1} \times C_{q-1}$, which is cyclic only if $\gcd(p - 1, q - 1) = 1$. Both numbers are even, so this never happens: for the toy key the largest order is 780, far below $\varphi(n) = 3120$. RSA's correctness therefore rests on Euler's theorem, which needs no generator.

<Quiz id="q6" />

## Faster RSA decryption with the CRT {#rsa-crt}

Decryption computes $c^d \bmod n$ with a 2048-bit $n$ and a $d$ of about the same length. The key owner knows $p$ and $q$ and can instead work in the two smaller rings and recombine:

$$
\begin{aligned}
d_p &= d \bmod (p - 1), & m_p &= c^{d_p} \bmod p,\\
d_q &= d \bmod (q - 1), & m_q &= c^{d_q} \bmod q.
\end{aligned}
$$

Fermat's theorem justifies the shorter exponents: modulo $p$, exponents matter only modulo $p - 1$. The message is the unique $m$ modulo $n$ with $m \equiv m_p \pmod p$ and $m \equiv m_q \pmod q$.

**Where the factor of four comes from.** With schoolbook arithmetic, one $k$-bit modular multiplication costs about $c k^2$ for some constant $c$, and an exponentiation with a $k$-bit exponent needs about $k$ of them, about $c k^3$ in all. Two exponentiations with $k/2$-bit numbers and exponents cost

$$2 \cdot c \left(\tfrac{k}{2}\right)^3 = \frac{c k^3}{4}.$$

The CRT version is therefore about 4 times faster. The figure is approximate: it comes from the $k^3$ cost model, ignores the recombination, and shrinks when multiplication is faster than schoolbook.

![Two lanes. The top lane, labelled direct, has the ciphertext c entering one long box, exponent d modulo n, 2048-bit, which outputs m; its cost is c k cubed. The bottom lane, labelled with the CRT, sends c into two shorter boxes, exponent dp modulo p and exponent dq modulo q, each 1024-bit; their outputs mp and mq enter a box labelled combine, which outputs m. Its cost is 2 times c times (k over 2) cubed, which is c k cubed over 4.](figures/rsa-crt.svg)

*Figure 4. Direct decryption against CRT decryption. Two half-size exponentiations cost about a quarter of one full-size exponentiation.*

For this reason the PKCS #1 standard lets an RSA private key be stored as the quintuple $(p, q, d_p, d_q, q_{\mathrm{inv}})$, with $q_{\mathrm{inv}} = q^{-1} \bmod p$, instead of only $(n, d)$.

**Garner's recombination.** The general CRT formula would multiply by full-size numbers and reduce modulo $n$. Garner's mixed-radix form needs only arithmetic modulo $p$ and one ordinary multiplication:

$$h = q_{\mathrm{inv}}\,(m_p - m_q) \bmod p, \qquad m = m_q + h\,q.$$

It works because $m \equiv m_q \pmod q$ by construction, and modulo $p$, $m \equiv m_q + (m_p - m_q) q^{-1} q = m_p$. For the toy key, $d_p = 2753 \bmod 60 = 53$, $d_q = 2753 \bmod 52 = 49$ and $q_{\mathrm{inv}} = 53^{-1} \bmod 61 = 38$. The ciphertext 2790 reduces to 45 modulo 61 and to 34 modulo 53, giving $m_p = 45^{53} \bmod 61 = 4$ and $m_q = 34^{49} \bmod 53 = 12$. Then $h = 38 \cdot (4 - 12) = -304 \equiv 1 \pmod{61}$, and $m = 12 + 1 \cdot 53 = 65$.

```python title="rsacrt.py"
def rsa_crt_keys(p, q, e):
    d = pow(e, -1, (p - 1) * (q - 1))
    return d, d % (p - 1), d % (q - 1), pow(q, -1, p)


def decrypt_crt(c, p, q, dp, dq, qinv):
    mp = pow(c % p, dp, p)                # half-size exponentiations
    mq = pow(c % q, dq, q)
    h = qinv * (mp - mq) % p              # Garner's recombination
    return mq + h * q


p, q, e = 61, 53, 17                      # a toy key, for learning only
d, dp, dq, qinv = rsa_crt_keys(p, q, e)
print(f"d = {d}, dp = {dp}, dq = {dq}, qinv = {qinv}")
print("2790 decrypts to", decrypt_crt(2790, p, q, dp, dq, qinv))

p, q, e = 2**127 - 1, 2**521 - 1, 65537   # known primes, much larger
d, *crt_key = rsa_crt_keys(p, q, e)
n = p * q
assert all(decrypt_crt(pow(m, e, n), p, q, *crt_key) == pow(pow(m, e, n), d, n)
           for m in [0, 1, 2, 3**200, n - 1])
print("CRT and direct decryption agree for the large key")
```

```text output-of="rsacrt"
d = 2753, dp = 53, dq = 49, qinv = 38
2790 decrypts to 65
CRT and direct decryption agree for the large key
```

The [hardware-security chapter on public-key operations](/public-key-operations-in-hardware#crt) shows how accelerators schedule the two half-size exponentiations.

<Quiz id="q7" />

## A fault that factors the modulus {#crt-fault}

Splitting the work has a cost that Boneh, DeMillo and Lipton pointed out in 1997. Suppose a glitch in the hardware, from a voltage spike or a stray particle, corrupts the half modulo $p$ while the half modulo $q$ comes out right. The output $\tilde m$ is then wrong, yet still correct modulo $q$:

$$\tilde m \not\equiv m \pmod p, \qquad \tilde m \equiv m \pmod q.$$

So $q$ divides $m - \tilde m$ and $p$ does not, and $\gcd(m - \tilde m, n) = q$. Even without the correct output, $\tilde m^e \equiv c$ holds modulo $q$ but not modulo $p$, so $\gcd(\tilde m^e - c, n) = q$, an observation due to Lenstra. One faulty output factors the modulus. In the toy key, a fault that turns $m_p = 4$ into 5 makes Garner output 2079 instead of 65:

```python title="fault.py"
from math import gcd

p, q, e = 61, 53, 17                      # the toy key, for learning only
n, d = p * q, pow(e, -1, (p - 1) * (q - 1))
dp, dq, qinv = d % (p - 1), d % (q - 1), pow(q, -1, p)
c = 2790


def private_op(c, fault=0):
    mp = (pow(c, dp, p) + fault) % p      # a glitch can corrupt the half mod p
    mq = pow(c, dq, q)
    return mq + (qinv * (mp - mq) % p) * q


good, bad = private_op(c), private_op(c, fault=1)
print("correct output", good, " faulty output", bad)
print("gcd(bad^e - c, n) =", gcd(pow(bad, e, n) - c, n))
for out in (good, bad):                   # the defence: check before release
    print(out, "released" if pow(out, e, n) == c else "withheld")
```

```text output-of="fault"
correct output 65  faulty output 2079
gcd(bad^e - c, n) = 53
65 released
2079 withheld
```

The defence is in the last two lines: before releasing a result, raise it to the public exponent and compare with the input. With a small $e$ such as 65537 the check costs a few percent of the decryption. Signatures are the classic target, because a signer returns its output to anyone who asks. The [chapter on fault attacks](/fault-attacks-on-rsa-and-ecc#bellcore) studies which faults leak a factor and how hardened implementations check.

<Quiz id="q8" />

## Secret sharing and residue arithmetic {#crt-other}

**Sharing a secret.** Choose pairwise coprime moduli, one per party, and give party $i$ the share $s_i = s \bmod n_i$. Any group whose moduli multiply to more than $s$ can reconstruct $s$ with the CRT, because $s$ is then the unique solution below their product. With moduli 11, 13 and 17 and secret $s = 100$, the shares are 1, 9 and 15. Any two parties suffice, since the smallest product, $11 \cdot 13 = 143$, exceeds 100. A single share does leak something, the remainder of $s$ modulo that party's number, and practical CRT schemes choose the moduli and pad the secret to limit this. Shamir's scheme, which interpolates a polynomial over a finite field, is simpler to analyse and more flexible, and it is the usual choice.

**Arithmetic in pieces.** A residue number system represents a large number by its residues modulo several small coprime moduli and adds or multiplies each residue independently, with no carries passing between them. With moduli 3, 5 and 7, the numbers 8 and 13 become $(2, 3, 1)$ and $(1, 3, 6)$; multiplying coordinatewise gives $(2, 4, 6)$, and the CRT turns that back into 104, which is $8 \cdot 13$. Hardware uses this to run many narrow multipliers in parallel, and large-integer software uses it to split one huge product into many word-sized ones.

## A last exercise {#exercise}

A toy RSA key has $p = 5$, $q = 11$ and $e = 3$. Decrypt $c = 52$ with the CRT and Garner's formula, then check the answer by encrypting it.

> [!SOLUTION] Show solution
> 1. $n = 55$ and $\varphi(n) = 4 \cdot 10 = 40$. Since $3 \cdot 27 = 81 = 2 \cdot 40 + 1$, $d = 27$.
> 2. $d_p = 27 \bmod 4 = 3$ and $d_q = 27 \bmod 10 = 7$. Also $q_{\mathrm{inv}} = 11^{-1} \bmod 5 = 1$, because $11 \equiv 1 \pmod 5$.
> 3. Modulo 5: $52 \equiv 2$, and $m_p = 2^3 = 8 \equiv 3$.
> 4. Modulo 11: $52 \equiv 8$. Then $8^2 = 64 \equiv 9$, $8^4 \equiv 81 \equiv 4$, and $m_q = 8^7 = 8^4 \cdot 8^2 \cdot 8 \equiv 4 \cdot 9 \cdot 8 = 288 \equiv 2$.
> 5. Garner: $h = 1 \cdot (3 - 2) \bmod 5 = 1$, so $m = 2 + 1 \cdot 11 = 13$.
> 6. Check: $13^3 = 2197 = 39 \cdot 55 + 52$, so $13^3 \equiv 52 \pmod{55}$.
>
> $$m = 13.$$

Every structure in this chapter was built from the integers modulo $n$. The [next chapter](/finite-fields) builds fields of other sizes, such as the 256-element field inside AES, by computing with polynomials modulo an irreducible polynomial.
