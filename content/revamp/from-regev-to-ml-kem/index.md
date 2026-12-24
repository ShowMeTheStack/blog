---
title: "From Regev to ML-KEM: Rings, NTT and K-PKE"
slug: "from-regev-to-ml-kem"
date: "2026-12-24"
updated: "2026-12-24"
description: "How Regev's learning-with-errors encryption becomes K-PKE, the scheme inside ML-KEM: a small matrix of polynomials grown from a seed, binomial noise, compressed ciphertexts, and the number-theoretic transform that multiplies polynomials modulo 3329 quickly. A toy instance with q = 17 is worked by hand."
tags: [quantum-computing, post-quantum, ml-kem, kyber, module-lwe, ntt, lattices]
series: "quantum-computing"
series_order: 33
teaches: [qc-module-lwe, qc-centred-binomial-noise, qc-ciphertext-compression, qc-number-theoretic-transform, qc-k-pke]
mentions: [learning-with-errors, quantum-fourier-transform, shake-xof, decryption-failure]
prerequisites: [learning-with-errors, lattices]
merged_from: []
---

In August 2024 NIST published FIPS 203, the standard for ML-KEM, a key-encapsulation mechanism designed to stay secure against quantum computers. Browsers and servers already use it widely, combined with the classical X25519 exchange. ML-KEM is the standardised form of Kyber, and at its centre sits an encryption scheme the standard calls K-PKE. K-PKE is the learning-with-errors encryption of the [previous chapter](/learning-with-errors), rebuilt so that it runs fast and its keys and ciphertexts are small.

This chapter follows the rebuilding. It makes five engineering decisions, shows how the number-theoretic transform makes multiplication of polynomials cheap, writes K-PKE out in full and derives exactly when it decrypts correctly, and then runs a version small enough to check with pencil and paper. The [next chapter](/ml-kem-fo-transform-and-hybrids) shows why K-PKE must not be used on its own and how ML-KEM wraps it.

**Prerequisites:** [Learning with errors](/learning-with-errors) for Regev's scheme, [lattices](/lattices) for what makes it hard, [modular arithmetic](/modular-arithmetic) and [finite fields](/finite-fields) for computing modulo a prime, and the [quantum Fourier transform](/the-quantum-fourier-transform) for one comparison.

## Regev's scheme and what it costs {#regev}

In the version of Regev's scheme from the [previous chapter](/learning-with-errors), the secret key is a short vector $s$ with entries modulo $q$. The public key is a uniformly random $n \times n$ matrix $A$ together with $t = As + e$, where $e$ is a vector of small errors. To encrypt a bit $b$, the sender picks a short random vector $y$ and small errors $e_1$ and $e_2$, and sends

$$
\begin{aligned}
u &= A^{T} y + e_1,\\
v &= t^{T} y + e_2 + b \cdot \lceil q/2 \rfloor .
\end{aligned}
$$

The receiver computes $v - s^{T} u$. The large terms cancel, what is left is $b \cdot \lceil q/2 \rfloor$ plus a small noise, and rounding to the nearer of $0$ and $q/2$ gives back $b$. Here $\lceil \cdot \rfloor$ means rounding to the nearest integer, with halves rounded up.

The trouble is size. The matrix $A$ has $n^2$ entries. With $n = 256$ and $q = 3329$, the values ML-KEM uses, that is 65,536 numbers of $\log_2 3329 \approx 11.7$ bits each, about 96 kB for a single public key, and computing $As$ takes 65,536 multiplications. Kyber's designers wanted three things: speed, small keys and ciphertexts, and a comfortable margin against the best known attacks. They got them by making five decisions.

1. Replace the matrix of integers with a small matrix of polynomials.
2. Send a short seed instead of the matrix.
3. Draw the noise from a centred binomial distribution.
4. Compress the ciphertext.
5. Fix $n = 256$ and $q = 3329$, so that a fast transform multiplies the polynomials.

The first four come next, and the fifth has a section of its own.

## Decision 1: a small matrix of polynomials {#modules}

> [!DEFINITION] The polynomial ring
> $R_q = \mathbb{Z}_q[x]/(x^n + 1)$ is the set of polynomials of degree less than $n$ with coefficients modulo $q$. Two of them are multiplied as ordinary polynomials, then every $x^n$ is replaced by $-1$, so the result again has degree less than $n$.

The rule $x^n = -1$ has a simple picture. Multiplying by $x$ moves every coefficient up one place, and the top coefficient wraps around to the bottom with its sign flipped. In $\mathbb{Z}_{17}[x]/(x^4 + 1)$, for example,

$$
\begin{aligned}
x \cdot (3 + 5x + 2x^3) &= -2 + 3x + 5x^2\\
&= 15 + 3x + 5x^2 .
\end{aligned}
$$

A ring with this wrap-around sign is called **negacyclic**. Multiplying a fixed polynomial $a$ by a secret $s$ is a linear map on the $n$ coefficients of $s$, so it has an $n \times n$ matrix. Each column of that matrix is the previous column shifted down by one, with the entry that wraps around negated. One polynomial, $n$ numbers, therefore describes a whole $n \times n$ matrix.

**Ring-LWE** takes $A$ to be one such polynomial. **Module-LWE** takes $A$ to be a $k \times k$ matrix whose entries are polynomials, and $s$, $e$ and $t$ to be vectors of $k$ polynomials. Written out over the integers, $A$ is then a $kn \times kn$ matrix built from $k^2$ negacyclic blocks. The assumption is that $(A, As + e)$ still looks uniformly random with this structure. The attacks used to set ML-KEM's parameters treat it as an ordinary LWE problem in dimension $kn$.

ML-KEM uses Module-LWE with $n = 256$ fixed and $k \in \{2, 3, 4\}$, and $k$ alone sets the security level: ML-KEM-512 has $k = 2$, ML-KEM-768 has $k = 3$ and ML-KEM-1024 has $k = 4$, so the number in the name is $256k$. One implementation of arithmetic on polynomials of 256 coefficients serves all three, and only the loop bound $k$ changes. For $k = 3$ the matrix holds 9 polynomials of 256 coefficients, each of 12 bits, which is

$$
9 \times 256 \times 12 = 27{,}648 \text{ bits} = 3456 \text{ bytes},
$$

against about 96 kB for Regev's matrix.

![Two panels. Top left: Regev's public matrix drawn as a large square grid, labelled 256 by 256 numbers, about 96 kB. Top right: ML-KEM-768's matrix drawn as a 3 by 3 grid of boxes, each box one polynomial of 256 coefficients, labelled 3456 bytes. Bottom: a small box holding the 32-byte seed rho, an arrow through SHAKE128, and the same 3 by 3 grid, showing that the public key carries only the seed.](figures/modules.svg)

*Figure 1. Regev's matrix against ML-KEM-768's matrix of polynomials, and the seed that replaces it in the public key.*

## Decision 2: grow the matrix from a seed {#seed}

The matrix $A$ is public and uniformly random, and nobody needs to remember any particular one, so there is no reason to send it. Key generation picks a 32-byte seed $\rho$ and expands it into $A$ with SHAKE128, an **extendable-output function** (XOF): a hash function that returns as many output bytes as it is asked for. Each of the $k^2$ entries gets its own output stream, from SHAKE128 applied to $\rho$ followed by two index bytes. The public key is $t$ and $\rho$, and anyone who holds it rebuilds the same $A$.

Security is unaffected under a standard idealisation. If SHAKE128 behaves like a random oracle, a function whose outputs are independent and uniform, then $A$ is uniformly random exactly as LWE assumes. The price is time: both parties spend part of their work regenerating $A$.

## Decision 3: binomial noise {#cbd}

Regev's security proof uses errors from a discrete Gaussian distribution. Sampling that distribution needs tables of probabilities or floating-point arithmetic, often with a rejection loop, and an implementation whose running time depends on the sampled value tells a timing attacker something about the secret. Kyber uses a distribution that needs nothing but fair coins.

> [!DEFINITION] Centred binomial distribution
> $\mathrm{CBD}_\eta$ takes $2\eta$ fair random bits $a_1, \dots, a_\eta, b_1, \dots, b_\eta$ and outputs
> $$
> (a_1 + \dots + a_\eta) - (b_1 + \dots + b_\eta),
> $$
> a whole number from $-\eta$ to $\eta$.

Each coin has mean $1/2$ and variance $1/4$. The two sums have the same mean, so the output has mean 0. Its $2\eta$ terms are independent, and negating a term leaves its variance unchanged, so the variance is

$$
2\eta \cdot \tfrac{1}{4} = \tfrac{\eta}{2}.
$$

For $\eta = 2$ there are 16 equally likely patterns of four coins. The output is 0 for 6 of them, $\pm 1$ for 4 each and $\pm 2$ for 1 each, so the variance is $(2 \cdot 4 \cdot 1 + 2 \cdot 1 \cdot 4)/16 = 1$. ML-KEM uses exactly two values, $\eta = 2$ and $\eta = 3$, and $\eta = 3$ gives variance $3/2$. Sampling takes bits, additions and subtractions: no floating point, no rejection loop and no secret-dependent timing.

<details><summary>Full program: the exact distribution of CBD for both values of eta</summary>

```python title="cbd.py"
# The centred binomial distribution CBD_eta: exact probabilities, mean and variance.
# Toy code for learning; real systems use a vetted ML-KEM library.
from fractions import Fraction
from itertools import product

for eta in (2, 3):
    counts = {}
    for bits in product((0, 1), repeat=2 * eta):      # every pattern of 2*eta fair coins
        x = sum(bits[:eta]) - sum(bits[eta:])
        counts[x] = counts.get(x, 0) + 1
    total = 2 ** (2 * eta)
    p = {x: Fraction(c, total) for x, c in counts.items()}
    mean = sum(x * px for x, px in p.items())
    var = sum(x * x * px for x, px in p.items()) - mean ** 2
    table = "  ".join(f"{x:+d}:{counts[x]}/{total}" for x in sorted(counts))
    print(f"eta={eta}  {table}")
    print(f"       mean {mean}, variance {var}")
```

```text id="cbd-out"
eta=2  -2:1/16  -1:4/16  +0:6/16  +1:4/16  +2:1/16
       mean 0, variance 1
eta=3  -3:1/64  -2:6/64  -1:15/64  +0:20/64  +1:15/64  +2:6/64  +3:1/64
       mean 0, variance 3/2
```

</details>

<Quiz id="q1" />

## Decision 4: compress the ciphertext {#compression}

A coefficient modulo 3329 needs 12 bits, since $2^{11} < 3329 < 2^{12}$. Decryption, however, only asks whether a coefficient is nearer $0$ or nearer $q/2$, so most of those bits carry nothing the receiver needs. Kyber rounds each ciphertext coefficient to one of $2^d$ evenly spaced levels and sends only the $d$-bit level number.

> [!DEFINITION] Compression
> For $0 < d < 12$,
> $$
> \begin{aligned}
> \mathrm{Compress}_d(x) &= \lceil (2^d/q)\, x \rfloor \bmod 2^d,\\
> \mathrm{Decompress}_d(y) &= \lceil (q/2^d)\, y \rfloor .
> \end{aligned}
> $$

Picture $\mathbb{Z}_q$ as a clock face with $q$ positions and $2^d$ marked points spaced evenly around it. Compression finds the marked point nearest to $x$ and sends its number, and decompression returns the position of that point. The $\bmod 2^d$ handles the top of the clock: a value just below $q$ is nearest to the point at $q$, which is the same position as 0, so the bin of level 0 also collects the top end of $\mathbb{Z}_q$.

![A circle standing for the numbers 0 to 3328 modulo 3329, with eight marked points at 0, 416, 832, 1248, 1665, 2081, 2497 and 2913, labelled with levels 0 to 7. Each level owns the arc of values nearest to it, shaded alternately. The arc of level 0 straddles the top of the circle and includes 3121 to 3328. An example value 1000 is drawn on the arc of level 2 with an arrow to the point 832, a move of 168.](figures/compress-circle.svg)

*Figure 2. Compression with $d = 3$ seen on the circle $\mathbb{Z}_{3329}$. Every value moves to the nearest of eight points, and the values just below 3329 belong to level 0.*

> [!THEOREM] Round-trip error
> For every $x$ in $\mathbb{Z}_q$, the value $x' = \mathrm{Decompress}_d(\mathrm{Compress}_d(x))$ satisfies
> $$
> |x' - x \bmod q| \le \lceil q/2^{d+1} \rfloor ,
> $$
> where the distance is measured around the circle, taking the representative of $x' - x$ between $-q/2$ and $q/2$.

> [!PROOF]
> Let $z = \lceil (2^d/q)\,x \rfloor$ before the reduction modulo $2^d$. Rounding moves a number by at most $1/2$, so $|z - (2^d/q)\,x| \le 1/2$, and multiplying by $q/2^d$ gives $|(q/2^d)\,z - x| \le q/2^{d+1}$. Decompression rounds $(q/2^d)\,z$ once more, adding at most $1/2$, so the integer $\lceil (q/2^d)\,z \rfloor - x$ has absolute value at most $q/2^{d+1} + 1/2$. An integer no larger than $a + 1/2$ is no larger than $\lceil a \rfloor$, which gives the bound. Finally, replacing $z$ by $z - 2^d$ changes $(q/2^d)\,z$ by exactly $q$, so the reduction modulo $2^d$ changes the result only by a multiple of $q$.

Two points in the statement matter. The bound is on the round trip, the change from $x$ to $x'$, and says nothing about the size of the compressed number itself. And the distance is taken modulo $q$: for $x = 3328$ and $d = 3$, $x'$ is 0, which is one step away around the circle even though the integers differ by 3328.

ML-KEM compresses the vector $u$ with $d_u = 10$ or $11$ and the polynomial $v$ with $d_v = 4$ or $5$. The program below computes the worst round-trip error over all 3329 inputs for these values and for $d = 1$. In every case the bound is attained, so it cannot be improved.

```python title="compress.py"
# Compress_d and Decompress_d for q = 3329, and the worst round-trip error.
# Toy code for learning; real systems use a vetted ML-KEM library.
Q = 3329


def compress(x, d):            # round(2^d * x / q) mod 2^d, halves rounding up
    return ((x << (d + 1)) + Q) // (2 * Q) % (1 << d)


def decompress(y, d):          # round(q * y / 2^d)
    return ((Q * y << 1) + (1 << d)) >> (d + 1)


def dist(a, b):                # distance between a and b around the circle Z_q
    r = (a - b) % Q
    return min(r, Q - r)


for d in (1, 4, 5, 10, 11):
    worst = max(dist(decompress(compress(x, d), d), x) for x in range(Q))
    bound = (Q + (1 << d)) >> (d + 1)                  # round(q / 2^(d+1))
    print(f"d={d:2d}: {1 << d:4d} levels, worst error {worst:3d}, bound {bound:3d}")

ones = [x for x in range(Q) if compress(x, 1) == 1]
print("Compress_1 is 1 on", ones[0], "to", ones[-1], "; Decompress_1(1) =", decompress(1, 1))
print("Compress_3(3200) =", compress(3200, 3), "(the top of the circle wraps to 0)")
```

```text id="compress-out"
d= 1:    2 levels, worst error 832, bound 832
d= 4:   16 levels, worst error 104, bound 104
d= 5:   32 levels, worst error  52, bound  52
d=10: 1024 levels, worst error   2, bound   2
d=11: 2048 levels, worst error   1, bound   1
Compress_1 is 1 on 833 to 2496 ; Decompress_1(1) = 1665
Compress_3(3200) = 0 (the top of the circle wraps to 0)
```

With $d = 10$ a coefficient of $u$ moves by at most 2, because $q/2^{11} \approx 1.63$ rounds to 2. With $d = 4$ a coefficient of $v$ moves by up to 104, since $q/32 \approx 104.03$. That sounds like a lot, but the receiver only has to tell 0 from 1665, half the circle apart.

The message itself is the case $d = 1$. Encryption turns each message bit into $\mathrm{Decompress}_1(\text{bit})$, which is 0 for a 0 bit and $\lceil q/2 \rfloor = 1665$ for a 1 bit. Decryption applies $\mathrm{Compress}_1$, which returns 1 exactly on the residues 833 to 2496, the half of the circle nearer to $q/2$ than to 0.

<Quiz id="q2" />

## Decision 5: n = 256, q = 3329 and the number-theoretic transform {#ntt}

Every K-PKE operation multiplies polynomials in $R_q$. With $k = 3$, key generation computes 9 products, encryption 12 and decryption 3. Multiplying two polynomials of degree 255 the schoolbook way takes $256^2 = 65{,}536$ multiplications in $\mathbb{Z}_q$, plus the negacyclic wrap-around. The fifth decision chooses $n$ and $q$ so that a few thousand multiplications suffice.

### Evaluate, multiply, interpolate {#evaluate}

If a polynomial has degree below $n$, its values at any $n$ different points pin it down completely. That suggests a three-step product: evaluate both polynomials at the same $n$ points, multiply the values in pairs ($n$ multiplications), and interpolate the polynomial that has those values. Evaluating at arbitrary points costs $n^2$ operations, which gains nothing. The gain comes from choosing the points to be the powers of a root of unity $\omega$, a number with $\omega^n = 1$. Then the values

$$
\hat f_j = f(\omega^j) = \sum_{i} f_i\, \omega^{ij}
$$

form the discrete Fourier transform of the coefficients, and a network of small steps called butterflies computes them in about $n \log_2 n$ operations. Over the complex numbers this is the fast Fourier transform. Over $\mathbb{Z}_q$, when $\mathbb{Z}_q$ contains a suitable root of unity, it is the **number-theoretic transform** (NTT).

> [!EXAMPLE] Multiplying in the toy ring by evaluation
> In $\mathbb{Z}_{17}[x]/(x^4 + 1)$ the polynomial $x^4 + 1$ has four roots, $2$, $8$, $9$ and $15$, because $2^4 = 16 = -1$ modulo 17 and the other three are odd powers of 2. Evaluating at a root is the same as reducing modulo $x - \text{root}$, and since $x^4 + 1$ vanishes there, the wrap-around is respected automatically. Take $A = 12 + 13x + x^2 + 8x^3$ and $s = x^2 - x^3$, the key of the [toy instance](#toy). At $x = 2$, $A(2) = 106 \equiv 4$ and $s(2) = -4 \equiv 13$, whose product is $52 \equiv 1$. The product $As = 12 + 10x + 3x^2 + x^3$, computed later by the shift rule, also gives $52 \equiv 1$ at $x = 2$. The same holds at 8, 9 and 15, so four multiplications of values, plus evaluation and interpolation, give the product.

The NTT and the [quantum Fourier transform](/the-quantum-fourier-transform) are the same linear map, the matrix of powers of a root of unity, applied to different objects. The QFT acts on the $2^n$ amplitudes of a quantum state, which no one can read out, and [Shor's algorithm](/shors-algorithm) uses it to find a period by interference. The NTT acts on 256 ordinary numbers modulo $q$ that a program reads and writes, and Kyber uses it to multiply polynomials. It is classical arithmetic and gives no quantum speedup.

### Why q = 3329 {#q3329}

Multiplication in $R_q$ is modulo $x^{256} + 1$. A root $r$ of this polynomial satisfies $r^{256} = -1$ and $r^{512} = 1$, so it has order 512, and a group of order $q - 1$ has an element of order 512 only when 512 divides $q - 1$. The designers chose a smaller prime that falls one step short:

$$
\begin{aligned}
q &= 3329 = 13 \cdot 2^8 + 1,\\
q - 1 &= 3328 = 2^8 \cdot 13 .
\end{aligned}
$$

So $\mathbb{Z}_{3329}$ has elements of order 256 but none of order 512. The standard uses $\zeta = 17$, which has order 256, with $\zeta^{128} \equiv -1$ and $\zeta^{256} \equiv 1$ modulo 3329. The polynomial $x^{256} + 1$ has no root at all in $\mathbb{Z}_{3329}$, and the transform stops one level early, as the next part shows. In exchange, every coefficient fits in 12 bits, keys and ciphertexts are smaller, and the arithmetic is cheaper. The first published Kyber used $q = 7681 = 15 \cdot 512 + 1$, which has a 512th root of unity and a complete transform. The second round of the NIST competition moved to 3329, with the noise and compression parameters chosen again so that the noise stays well inside the smaller margin $q/4$.

<details><summary>Full program: the roots of unity modulo 3329 and the 128 quadratic factors</summary>

```python title="zeta.py"
# Why q = 3329 and zeta = 17: the roots of unity, and x^256 + 1 as 128 quadratics.
# Toy code for learning; real systems use a vetted ML-KEM library.
Q, ZETA = 3329, 17


def bitrev7(i):                        # reverse the seven bits of i
    return int(f"{i:07b}"[::-1], 2)


print("q - 1 =", Q - 1, "= 256 *", (Q - 1) // 256)
order = next(e for e in range(1, Q) if pow(ZETA, e, Q) == 1)
print("order of 17:", order, "; 17^128 mod q =", pow(ZETA, 128, Q), "= -1")
print("512 divides q - 1:", (Q - 1) % 512 == 0)

exps = [2 * bitrev7(i) + 1 for i in range(128)]
gammas = [pow(ZETA, x, Q) for x in exps]
print("first exponents:", exps[:4], "last:", exps[-1], "; distinct gammas:", len(set(gammas)))
# Euler's criterion: g is a square mod q exactly when g^((q-1)/2) = 1
print("some gamma is a square:", any(pow(g, (Q - 1) // 2, Q) == 1 for g in gammas))

prod = [1]                             # multiply the 128 factors x^2 - gamma
for g in gammas:
    new = [0] * (len(prod) + 2)
    for i, c in enumerate(prod):
        new[i] = (new[i] - g * c) % Q
        new[i + 2] = (new[i + 2] + c) % Q
    prod = new
print("product is x^256 + 1:", prod == [1] + [0] * 255 + [1])
print("128^-1 mod q =", pow(128, -1, Q))
```

```text id="zeta-out"
q - 1 = 3328 = 256 * 13
order of 17: 256 ; 17^128 mod q = 3328 = -1
512 divides q - 1: False
first exponents: [1, 129, 65, 193] last: 255 ; distinct gammas: 128
some gamma is a square: False
product is x^256 + 1: True
128^-1 mod q = 3303
```

</details>

### Splitting x^256 + 1 into 128 quadratics {#split}

Since $\zeta^{128} = -1$, we can write $x^{256} + 1 = x^{256} - \zeta^{128}$, a difference of two squares:

$$
\begin{aligned}
x^{256} - \zeta^{128} &= (x^{128} - \zeta^{64})(x^{128} + \zeta^{64})\\
&= (x^{128} - \zeta^{64})(x^{128} - \zeta^{192}),
\end{aligned}
$$

using $-\zeta^{64} = \zeta^{128}\zeta^{64} = \zeta^{192}$. Each factor $x^{128} - \zeta^{a}$ with $a$ even splits the same way into $x^{64} - \zeta^{a/2}$ and $x^{64} - \zeta^{a/2 + 128}$, and so on. Seven halvings take the degree from 256 down to 2, and modulo 3329

$$
x^{256} + 1 = \prod_{i=0}^{127} \left(x^2 - \zeta^{2\,\mathrm{BitRev}_7(i) + 1}\right).
$$

$\mathrm{BitRev}_7(i)$ reverses the seven bits of $i$. The exponents $2\,\mathrm{BitRev}_7(i) + 1$ are the odd numbers from 1 to 255, listed in the order the halving produces them, 1, 129, 65, 193 and so on. The reversed order is bookkeeping that lets the butterflies of the next part work in place, and it is why the standard's table of powers of $\zeta$ looks scrambled.

![A tree with x^256 + 1 at the top. Its two children are x^128 minus zeta^64 and x^128 minus zeta^192. Their four children are x^64 minus zeta^32, zeta^160, zeta^96 and zeta^224. Dots stand for four more levels. The bottom row shows the first four of the 128 leaves, x^2 minus zeta^1, zeta^129, zeta^65 and zeta^193, then dots and the last leaf x^2 minus zeta^255. A label beside each split says that one level of splitting is one layer of 128 butterflies, seven layers in all, and that the tree stops at degree 2.](figures/split-tree.svg)

*Figure 3. Splitting $x^{256} + 1$ modulo 3329. Each level is one layer of the NTT, and the leaves are 128 quadratics that cannot be split further.*

The splitting stops at quadratics because $x^2 - \gamma$ would factor only if $\gamma$ were a square modulo $q$, and none of the 128 values $\gamma = \zeta^{2\,\mathrm{BitRev}_7(i)+1}$ is a square.

> [!PROOF]
> The nonzero residues modulo 3329 form a cyclic group of order 3328, and the squares form its subgroup of index 2, of order $1664 = 2^7 \cdot 13$. An element is a square exactly when its order divides 1664. Each $\gamma$ is an odd power of $\zeta$, and raising an element of order 256 to an odd exponent leaves its order at 256. Since 256 does not divide 1664, no $\gamma$ is a square, and every $x^2 - \gamma$ is irreducible.

The 128 quadratics are pairwise coprime, because their constants $\gamma$ are distinct, and their degrees add up to 256. By the Chinese remainder theorem for polynomials, $f$ is determined by its 128 remainders, so the map from $f$ to the list of remainders is a bijection of $\mathbb{Z}_q^{256}$. That map is the NTT of ML-KEM: for $i = 0, \dots, 127$,

$$
\begin{aligned}
\hat f_{2i} + \hat f_{2i+1}\, x &= f \bmod \left(x^2 - \gamma_i\right),\\
\gamma_i &= \zeta^{2\,\mathrm{BitRev}_7(i)+1} .
\end{aligned}
$$

Remainders respect products: the remainder of $fg$ is the product of the remainders, reduced again. So $\mathrm{NTT}(fg) = \mathrm{NTT}(f) \circ \mathrm{NTT}(g)$, where $\circ$ multiplies the 128 pairs one by one as linear polynomials modulo $x^2 - \gamma$:

$$
\begin{aligned}
&(a_0 + a_1 x)(b_0 + b_1 x)\\
&\quad \equiv (a_0 b_0 + a_1 b_1 \gamma) + (a_0 b_1 + a_1 b_0)\, x .
\end{aligned}
$$

This **base-case multiplication** costs 5 multiplications ($a_0 b_0$, $a_1 b_1$, the product with $\gamma$, $a_0 b_1$ and $a_1 b_0$), so all 128 pairs cost 640. Because the transform stops at degree 2, this step cannot be skipped: an implementation that multiplies the 256 outputs one by one, as for a complete NTT, gets a wrong answer.

<Quiz id="q3" />

### Butterflies {#butterflies}

The remainders are computed one level of the tree at a time. Suppose we hold $f$ modulo $x^{2m} - \gamma^2$, with coefficients $c_0, \dots, c_{2m-1}$, and write it as $f_{\mathrm{lo}} + x^m f_{\mathrm{hi}}$ with both halves of degree less than $m$. Modulo $x^m - \gamma$ we may replace $x^m$ by $\gamma$, and modulo $x^m + \gamma$ by $-\gamma$, so the two remainders are $f_{\mathrm{lo}} + \gamma f_{\mathrm{hi}}$ and $f_{\mathrm{lo}} - \gamma f_{\mathrm{hi}}$. Coefficient by coefficient this is the **butterfly**

$$
(c_j,\ c_{j+m}) \mapsto (c_j + \gamma c_{j+m},\ c_j - \gamma c_{j+m}),
$$

one multiplication and two additions. The first layer starts from $2m = 256$ with $\gamma^2 = -1$, so $\gamma = \zeta^{64}$. Every layer halves $m$ and performs 128 butterflies, and seven layers cost $7 \times 128 = 896$ multiplications.

![On the left, a butterfly: inputs c_j and c_j+m enter from the left; c_j+m is multiplied by gamma; the top output is c_j plus gamma c_j+m and the bottom output is c_j minus gamma c_j+m. On the right, two bars to scale: schoolbook multiplication, 65,536 multiplications, and the NTT route, 3,584 multiplications.](figures/butterfly.svg)

*Figure 4. One butterfly, and the cost of one product in $R_{3329}$ by the schoolbook method and through the NTT.*

The inverse transform runs the layers in reverse order, and each inverse butterfly returns twice the pair it undoes. The factors of 2 collect into $2^7 = 128$, so the standard multiplies every coefficient by $128^{-1} \equiv 3303$ once at the end, which makes the inverse cost $896 + 256 = 1152$ multiplications. One product in $R_q$ then costs two forward transforms, 640 base multiplications and one inverse, 3,584 in all against 65,536.

ML-KEM saves even that. Both keys hold transformed polynomials, $\hat t$ in the encryption key and $\hat s$ in the decryption key, and the matrix is sampled directly in the NTT domain, so key generation and encryption never transform them back. The function below is the forward transform as the standard writes it, with `ZETAS[i]` holding $\zeta^{\mathrm{BitRev}_7(i)}$.

```python id="ntt-core"
ZETAS = [pow(ZETA, bitrev7(i), Q) for i in range(128)]


def ntt(f):
    f, i, half = list(f), 1, 128
    while half >= 2:                        # seven layers: 128, 64, ..., 2
        for start in range(0, N, 2 * half):
            z = ZETAS[i]                    # the gamma of this split
            i += 1
            for j in range(start, start + half):
                t = mul(z, f[j + half])     # one butterfly
                f[j + half] = (f[j] - t) % Q
                f[j] = (f[j] + t) % Q
        half //= 2
    return f
```

The full program checks the transform three ways: its output pairs are the remainders of $f$ modulo the 128 quadratics, the inverse undoes it, and a product computed through it equals the schoolbook product. It also counts the multiplications.

```text id="ntt-out"
NTT(f) lists f mod x^2 - gamma_i: True
inverse NTT undoes NTT          : True
NTT product = schoolbook product: True
multiplications: schoolbook 65536 | forward NTT 896 | base products 640 | inverse NTT 1152
one product through the NTT     : 3584
```

<details><summary>Full program: the NTT of ML-KEM, checked against schoolbook multiplication</summary>

```python title="ntt.py"
# The number-theoretic transform of ML-KEM (FIPS 203, Algorithms 9 to 12), checked
# against schoolbook multiplication in Z_3329[x]/(x^256 + 1).
# Toy code for learning; real systems use a vetted ML-KEM library.
import random

Q, N, ZETA = 3329, 256, 17
MULS = [0]                                  # counts multiplications in Z_q


def bitrev7(i):
    return int(f"{i:07b}"[::-1], 2)


def mul(a, b):
    MULS[0] += 1
    return a * b % Q


ZETAS = [pow(ZETA, bitrev7(i), Q) for i in range(128)]


def ntt(f):
    f, i, half = list(f), 1, 128
    while half >= 2:                        # seven layers: 128, 64, ..., 2
        for start in range(0, N, 2 * half):
            z = ZETAS[i]                    # the gamma of this split
            i += 1
            for j in range(start, start + half):
                t = mul(z, f[j + half])     # one butterfly
                f[j + half] = (f[j] - t) % Q
                f[j] = (f[j] + t) % Q
        half //= 2
    return f


def ntt_inv(f):
    f, i, half = list(f), 127, 2
    while half <= 128:                      # the butterflies run backwards
        for start in range(0, N, 2 * half):
            z = ZETAS[i]
            i -= 1
            for j in range(start, start + half):
                t = f[j]
                f[j] = (t + f[j + half]) % Q
                f[j + half] = mul(z, f[j + half] - t)
        half *= 2
    return [mul(x, 3303) for x in f]        # 3303 = 128^-1 mod q


def base_mul(a0, a1, b0, b1, g):            # (a0 + a1 x)(b0 + b1 x) mod x^2 - g
    return ((mul(a0, b0) + mul(mul(a1, b1), g)) % Q,
            (mul(a0, b1) + mul(a1, b0)) % Q)


GAMMAS = [pow(ZETA, 2 * bitrev7(i) + 1, Q) for i in range(128)]


def mul_ntts(f, g):                         # 128 base-case products
    h = []
    for i in range(128):
        h += base_mul(f[2 * i], f[2 * i + 1], g[2 * i], g[2 * i + 1], GAMMAS[i])
    return h


def schoolbook(f, g):                       # n^2 products; x^256 = -1 wraps with a sign
    h = [0] * N
    for i in range(N):
        for j in range(N):
            p = mul(f[i], g[j])
            if i + j < N:
                h[i + j] = (h[i + j] + p) % Q
            else:
                h[i + j - N] = (h[i + j - N] - p) % Q
    return h


def counted(fn, *args):                     # result and multiplications used
    MULS[0] = 0
    out = fn(*args)
    return out, MULS[0]


if __name__ == "__main__":
    rng = random.Random(2026)               # fixed seed: the same run every time
    f = [rng.randrange(Q) for _ in range(N)]
    g = [rng.randrange(Q) for _ in range(N)]
    slow, n_school = counted(schoolbook, f, g)
    fh, n_fwd = counted(ntt, f)
    gh = ntt(g)
    hh, n_base = counted(mul_ntts, fh, gh)
    fast, n_inv = counted(ntt_inv, hh)
    rems = []                               # f mod (x^2 - gamma): put x^2 = gamma
    for gam in GAMMAS:
        rems += [sum(f[k] * pow(gam, k // 2, Q) for k in range(p, N, 2)) % Q for p in (0, 1)]
    print("NTT(f) lists f mod x^2 - gamma_i:", fh == rems)
    print("inverse NTT undoes NTT          :", ntt_inv(fh) == f)
    print("NTT product = schoolbook product:", fast == slow)
    print("multiplications: schoolbook", n_school, "| forward NTT", n_fwd,
          "| base products", n_base, "| inverse NTT", n_inv)
    print("one product through the NTT     :", 2 * n_fwd + n_base + n_inv)
```

</details>

<Quiz id="q4" />

## K-PKE, the encryption scheme inside ML-KEM {#k-pke}

FIPS 203 builds ML-KEM on an internal public-key encryption scheme, K-PKE, and states that K-PKE must not be used on its own. It is secure only against an attacker who watches, and the [next chapter](/ml-kem-fo-transform-and-hybrids) shows how an attacker who can submit ciphertexts for decryption breaks it.

### The ingredients {#ingredients}

K-PKE uses three functions built from SHA-3 and a few small helpers.

- $\mathrm{PRF}_\eta(s, N)$ is SHAKE256 applied to a 32-byte seed $s$ followed by a counter byte $N$, returning $64\eta$ bytes. That is exactly the $2\eta$ bits per coefficient that $\mathrm{CBD}_\eta$ needs for 256 coefficients. The counter increases after every call, so every call reads a different stream.
- $\mathrm{XOF}$ is SHAKE128. $\mathrm{SampleNTT}$ reads its output three bytes at a time, splits them into two 12-bit numbers, and keeps each one that is below $q$. The result is a uniform polynomial, already in the NTT domain. This rejection loop may take a variable time because the matrix is public.
- $G$ is SHA3-512, whose 64-byte output is split into two 32-byte seeds.
- $\mathrm{SamplePolyCBD}_\eta$ turns $64\eta$ bytes into a polynomial with $\mathrm{CBD}_\eta$ coefficients.
- $\mathrm{ByteEncode}_d$ packs 256 numbers of $d$ bits into $32d$ bytes, and $\mathrm{ByteDecode}_d$ unpacks them.

### Key generation, encryption and decryption {#algorithms}

**KeyGen**, from a 32-byte random seed $d$:

1. $(\rho, \sigma) \gets G(d \,\|\, k)$.
2. $\hat A[i][j] \gets \mathrm{SampleNTT}(\rho \,\|\, j \,\|\, i)$ for every $i$ and $j$.
3. Draw the $k$ polynomials of $s$ and then the $k$ of $e$ from $\mathrm{SamplePolyCBD}_{\eta_1}(\mathrm{PRF}_{\eta_1}(\sigma, N))$, increasing $N$ each time.
4. $\hat t \gets \hat A \circ \hat s + \hat e$, where $\hat s = \mathrm{NTT}(s)$ and $\hat e = \mathrm{NTT}(e)$.
5. The encryption key is $\mathrm{ek} = \mathrm{ByteEncode}_{12}(\hat t) \,\|\, \rho$ and the decryption key is $\mathrm{dk} = \mathrm{ByteEncode}_{12}(\hat s)$.

**Encrypt**, from ek, a 32-byte message $m$ (256 bits) and 32 bytes of randomness $r$:

1. Decode $\hat t$ and $\rho$ from ek and regenerate $\hat A$ from $\rho$.
2. Draw $y$ ($k$ polynomials) from $\mathrm{CBD}_{\eta_1}$, then $e_1$ ($k$ polynomials) and $e_2$ (one) from $\mathrm{CBD}_{\eta_2}$, all with $\mathrm{PRF}(r, N)$.
3. $u \gets \mathrm{NTT}^{-1}(\hat A^{T} \circ \hat y) + e_1$.
4. $\mu \gets \mathrm{Decompress}_1(m)$, which turns each bit into 0 or 1665.
5. $v \gets \mathrm{NTT}^{-1}(\hat t^{T} \circ \hat y) + e_2 + \mu$.
6. $c_1 \gets \mathrm{ByteEncode}_{d_u}(\mathrm{Compress}_{d_u}(u))$, $c_2 \gets \mathrm{ByteEncode}_{d_v}(\mathrm{Compress}_{d_v}(v))$, and the ciphertext is $c = c_1 \,\|\, c_2$.

**Decrypt**, from dk and $c$:

1. $u' \gets \mathrm{Decompress}_{d_u}(\mathrm{ByteDecode}_{d_u}(c_1))$ and $v' \gets \mathrm{Decompress}_{d_v}(\mathrm{ByteDecode}_{d_v}(c_2))$.
2. $w \gets v' - \mathrm{NTT}^{-1}(\hat s^{T} \circ \mathrm{NTT}(u'))$.
3. $m \gets \mathrm{ByteEncode}_1(\mathrm{Compress}_1(w))$.

Encryption draws no randomness of its own. The coins $r$ are an input, so the ciphertext is a deterministic function of ek, $m$ and $r$, and the same three inputs always give the same ciphertext. The Fujisaki-Okamoto transform in the next chapter depends on this.

The program below implements the three algorithms with the ML-KEM-768 parameters ($k = 3$, $\eta_1 = \eta_2 = 2$, $d_u = 10$, $d_v = 4$), using `hashlib` for SHAKE and SHA-3 and the NTT of the previous section. Here are encryption and the first two steps of decryption.

```python id="kpke-core"
def encrypt(ek, m, r):
    t = [decode(ek[384 * i:384 * i + 384], 12) for i in range(K)]
    A = matrix(ek[384 * K:])                # rebuilt from the 32-byte seed rho
    y = [ntt(sample_cbd(prf(ETA1, r, n), ETA1)) for n in range(K)]
    e1 = [sample_cbd(prf(ETA2, r, n), ETA2) for n in range(K, 2 * K)]
    e2 = sample_cbd(prf(ETA2, r, 2 * K), ETA2)
    u = [add(ntt_inv(dot([A[j][i] for j in range(K)], y)), e1[i]) for i in range(K)]
    mu = [decompress(bit, 1) for bit in decode(m, 1)]    # each bit becomes 0 or 1665
    v = add(ntt_inv(dot(t, y)), e2, mu)
    c1 = b"".join(encode([compress(x, DU) for x in p], DU) for p in u)
    return c1 + encode([compress(x, DV) for x in v], DV)


def decrypt_w(dk, c):                       # w = v' - s^T u'
    u = [[decompress(x, DU) for x in decode(c[320 * i:320 * i + 320], DU)] for i in range(K)]
    v = [decompress(x, DV) for x in decode(c[320 * K:], DV)]
    s = [decode(dk[384 * i:384 * i + 384], 12) for i in range(K)]
    su = ntt_inv(dot(s, [ntt(p) for p in u]))
    return [(a - b) % Q for a, b in zip(v, su)]
```

The main part generates a key pair from a fixed seed, encrypts one message, and checks the decryption, the determinism and the noise formula of the next part, which it recomputes independently with schoolbook products. Then it encrypts 300 more messages and records the largest noise coefficient it sees.

```text id="kpke-out"
ek 1184 bytes, dk 1152 bytes, ciphertext 1088 bytes
decrypts to the message: True
same (ek, m, r), same ciphertext: True
w - mu equals the noise formula: True
largest |noise| in this ciphertext: 241
300 more ciphertexts all decrypt: True ; largest |noise|: 317 of 831 allowed
```

The next chapter derives these sizes from the parameters. The last line is the subject of the next part.

<details><summary>Full program: K-PKE with the ML-KEM-768 parameters</summary>

```python title="kpke.py"
# K-PKE, the public-key encryption inside ML-KEM (FIPS 203, Algorithms 13 to 15),
# with the ML-KEM-768 parameters. For learning only: it is slow and not constant
# time, and K-PKE alone is not a safe KEM; real systems use a vetted ML-KEM library.
import hashlib
from ntt import Q, N, ntt, ntt_inv, mul_ntts, schoolbook

K, ETA1, ETA2, DU, DV = 3, 2, 2, 10, 4


def G(b):                                   # SHA3-512, split into two 32-byte seeds
    h = hashlib.sha3_512(b).digest()
    return h[:32], h[32:]


def prf(eta, s, n):                         # SHAKE256(s || n), 64*eta bytes
    return hashlib.shake_256(s + bytes([n])).digest(64 * eta)


def sample_cbd(B, eta):                     # CBD_eta from 2*eta bits per coefficient
    b = [(byte >> k) & 1 for byte in B for k in range(8)]
    return [(sum(b[2 * i * eta:2 * i * eta + eta]) - sum(b[2 * i * eta + eta:2 * (i + 1) * eta])) % Q
            for i in range(N)]


def sample_ntt(rho, j, i):                  # uniform NTT-domain polynomial from SHAKE128
    n = 504
    while True:                             # a longer SHAKE output extends the shorter one
        B, a = hashlib.shake_128(rho + bytes([j, i])).digest(n), []
        for p in range(0, n - 2, 3):
            for d in (B[p] + 256 * (B[p + 1] % 16), B[p + 1] // 16 + 16 * B[p + 2]):
                if d < Q and len(a) < N:
                    a.append(d)
            if len(a) == N:
                return a
        n += 168


def encode(F, d):                           # ByteEncode_d: 256 d-bit numbers in 32d bytes
    return sum(a << (d * i) for i, a in enumerate(F)).to_bytes(32 * d, "little")


def decode(B, d):
    v = int.from_bytes(B, "little")
    return [(v >> (d * i)) & ((1 << d) - 1) for i in range(N)]


def compress(x, d):
    return ((x << (d + 1)) + Q) // (2 * Q) % (1 << d)


def decompress(y, d):
    return ((Q * y << 1) + (1 << d)) >> (d + 1)


def add(*ps):
    return [sum(c) % Q for c in zip(*ps)]


def dot(row, vec):                          # sum of NTT-domain products
    return add(*[mul_ntts(a, b) for a, b in zip(row, vec)])


def matrix(rho):
    return [[sample_ntt(rho, j, i) for j in range(K)] for i in range(K)]


def keygen(d):
    rho, sigma = G(d + bytes([K]))
    A = matrix(rho)
    s = [ntt(sample_cbd(prf(ETA1, sigma, n), ETA1)) for n in range(K)]
    e = [ntt(sample_cbd(prf(ETA1, sigma, n), ETA1)) for n in range(K, 2 * K)]
    t = [add(dot(A[i], s), e[i]) for i in range(K)]
    return b"".join(encode(p, 12) for p in t) + rho, b"".join(encode(p, 12) for p in s)


def encrypt(ek, m, r):
    t = [decode(ek[384 * i:384 * i + 384], 12) for i in range(K)]
    A = matrix(ek[384 * K:])                # rebuilt from the 32-byte seed rho
    y = [ntt(sample_cbd(prf(ETA1, r, n), ETA1)) for n in range(K)]
    e1 = [sample_cbd(prf(ETA2, r, n), ETA2) for n in range(K, 2 * K)]
    e2 = sample_cbd(prf(ETA2, r, 2 * K), ETA2)
    u = [add(ntt_inv(dot([A[j][i] for j in range(K)], y)), e1[i]) for i in range(K)]
    mu = [decompress(bit, 1) for bit in decode(m, 1)]    # each bit becomes 0 or 1665
    v = add(ntt_inv(dot(t, y)), e2, mu)
    c1 = b"".join(encode([compress(x, DU) for x in p], DU) for p in u)
    return c1 + encode([compress(x, DV) for x in v], DV)


def decrypt_w(dk, c):                       # w = v' - s^T u'
    u = [[decompress(x, DU) for x in decode(c[320 * i:320 * i + 320], DU)] for i in range(K)]
    v = [decompress(x, DV) for x in decode(c[320 * K:], DV)]
    s = [decode(dk[384 * i:384 * i + 384], 12) for i in range(K)]
    su = ntt_inv(dot(s, [ntt(p) for p in u]))
    return [(a - b) % Q for a, b in zip(v, su)]


def decrypt(dk, c):
    return encode([compress(x, 1) for x in decrypt_w(dk, c)], 1)


def centred(x):                             # the representative of x in -1664..1664
    x %= Q
    return x - Q if x > Q // 2 else x


def noise(dk, c, m):                        # epsilon = w - mu, one number per coefficient
    mu = [decompress(bit, 1) for bit in decode(m, 1)]
    return [centred(a - b) for a, b in zip(decrypt_w(dk, c), mu)]


def predicted_noise(d, m, r, c):            # e^T y + e2 + c_v - s^T e1 - s^T c_u, in time domain
    _, sigma = G(d + bytes([K]))
    s = [sample_cbd(prf(ETA1, sigma, n), ETA1) for n in range(K)]
    e = [sample_cbd(prf(ETA1, sigma, n), ETA1) for n in range(K, 2 * K)]
    y = [sample_cbd(prf(ETA1, r, n), ETA1) for n in range(K)]
    e1 = [sample_cbd(prf(ETA2, r, n), ETA2) for n in range(K, 2 * K)]
    e2 = sample_cbd(prf(ETA2, r, 2 * K), ETA2)
    A = [[ntt_inv(p) for p in row] for row in matrix(G(d + bytes([K]))[0])]
    t = [add(*[schoolbook(A[i][j], s[j]) for j in range(K)], e[i]) for i in range(K)]
    u = [add(*[schoolbook(A[j][i], y[j]) for j in range(K)], e1[i]) for i in range(K)]
    mu = [decompress(bit, 1) for bit in decode(m, 1)]
    v = add(*[schoolbook(t[j], y[j]) for j in range(K)], e2, mu)
    u2 = [[decompress(x, DU) for x in decode(c[320 * i:320 * i + 320], DU)] for i in range(K)]
    v2 = [decompress(x, DV) for x in decode(c[320 * K:], DV)]
    cu = [[(a - b) % Q for a, b in zip(u2[i], u[i])] for i in range(K)]
    cv = [(a - b) % Q for a, b in zip(v2, v)]
    plus = add(*[schoolbook(e[i], y[i]) for i in range(K)], e2, cv)
    minus = add(*[schoolbook(s[i], e1[i]) for i in range(K)], *[schoolbook(s[i], cu[i]) for i in range(K)])
    return [centred(a - b) for a, b in zip(plus, minus)]


if __name__ == "__main__":
    d = bytes(range(32))                    # fixed seeds: the same run every time
    ek, dk = keygen(d)
    m = hashlib.sha3_256(b"message 0").digest()
    r = hashlib.sha3_256(b"coins 0").digest()
    c = encrypt(ek, m, r)
    print("ek", len(ek), "bytes, dk", len(dk), "bytes, ciphertext", len(c), "bytes")
    print("decrypts to the message:", decrypt(dk, c) == m)
    print("same (ek, m, r), same ciphertext:", encrypt(ek, m, r) == c)
    eps = noise(dk, c, m)
    print("w - mu equals the noise formula:", eps == predicted_noise(d, m, r, c))
    print("largest |noise| in this ciphertext:", max(abs(x) for x in eps))
    worst, ok, trials = 0, True, 300
    for i in range(1, trials + 1):
        m = hashlib.sha3_256(b"message %d" % i).digest()
        c = encrypt(ek, m, hashlib.sha3_256(b"coins %d" % i).digest())
        ok = ok and decrypt(dk, c) == m
        worst = max(worst, max(abs(x) for x in noise(dk, c, m)))
    print(trials, "more ciphertexts all decrypt:", ok, "; largest |noise|:", worst, "of 831 allowed")
```

</details>

<Quiz id="q5" />

### When decryption is correct {#correctness}

Strip away the encodings, the transforms and the compression, and K-PKE is Regev's scheme with polynomials: $t = As + e$, the ciphertext is $u = A^{T} y + e_1$ and $v = t^{T} y + e_2 + \mu$, and decryption computes $v - s^{T} u$ and rounds. Compression adds two more small errors. Write $u' = u + c_u$ and $v' = v + c_v$, where $c_u$ and $c_v$ obey the round-trip bound for $d_u$ and $d_v$. Then

$$
\begin{aligned}
w &= v' - s^{T} u'\\
&= t^{T} y + e_2 + \mu + c_v - s^{T}(A^{T} y + e_1 + c_u)\\
&= (As)^{T} y - s^{T} A^{T} y + e^{T} y\\
&\qquad + e_2 + \mu + c_v - s^{T} e_1 - s^{T} c_u .
\end{aligned}
$$

The terms with $A$ cancel: transposing a product reverses its order, $(As)^{T} = s^{T} A^{T}$, and polynomials commute, so $(As)^{T} y$ and $s^{T} A^{T} y$ are the same. What remains is $w = \mu + \varepsilon$ with

$$
\begin{aligned}
\varepsilon = {}& e^{T} y + e_2 + c_v\\
&- s^{T} e_1 - s^{T} c_u .
\end{aligned}
$$

Every term is a product of small things or a small thing, which is why $\varepsilon$ is small.

Each coefficient of $\mu$ is 0 or 1665, and $\mathrm{Compress}_1$ returns 1 exactly on 833 to 2496. A 1 bit decodes correctly when $1665 + \varepsilon$ lies in that range, that is when $-832 \le \varepsilon \le 831$, and a 0 bit when $-832 \le \varepsilon \le 832$. So every coefficient with

$$
|\varepsilon| < \lceil q/4 \rfloor = \lceil 832.25 \rfloor = 832
$$

decodes correctly, and 832 is the first value that can fail: a 1 bit with $\varepsilon = 832$ gives $1665 + 832 = 2497$, which decodes to 0. In the program's 300 encryptions the largest noise was 317, well inside the margin.

Lattice decryption therefore differs from RSA, where $m^{ed} \equiv m$ holds for every message. Decryption rounds, and a rare combination of noise terms can push a coefficient past the margin. The probability $\delta$ that a ciphertext fails is computed exactly in the design: $e^{T} y$, for example, is a sum of $256k$ products of binomial samples, so its distribution follows by convolving the distributions of the terms, and a union bound over the 256 coefficients gives $\delta$. FIPS 203 gives $\delta = 2^{-138.8}$ for ML-KEM-512, $2^{-164.8}$ for ML-KEM-768 and $2^{-174.8}$ for ML-KEM-1024.

Failures matter for security as well as for reliability. Each failure depends on the secret, so an attacker who learns which ciphertexts failed learns something about $s$, and $\delta$ has to stay far below anything an attacker could exploit with $2^{64}$ decryption queries, the number NIST told submitters to assume. This is why $q$ cannot shrink further, why the compression cannot get coarser, and why the transform in the next chapter must cope with an honest ciphertext that fails.

<Quiz id="q6" />

<Quiz id="q7" />

## A toy instance by hand {#toy}

The algebra works the same way for every $n$, so the scheme can be shrunk until a person can follow each step, far below the real 256. Take $n = 4$, $q = 17$ and $k = 1$, so that $A$ is a single polynomial and $A^{T} = A$, with $\eta_1 = \eta_2 = 1$, $d_u = 4$ and $d_v = 3$. The ring is $R_{17} = \mathbb{Z}_{17}[x]/(x^4 + 1)$. A polynomial is the list of its coefficients $[a_0, a_1, a_2, a_3]$, small values are written centred (so $-5$ means 12), and multiplying by $x$ shifts the list up one place, with the top coefficient wrapping to the bottom with its sign flipped.

**Key generation.** Let $A = [12, 13, 1, 8]$, $s = [0, 0, 1, -1]$, which is $x^2 - x^3$, and $e = [0, 1, 1, -1]$. Two shifts give $A x^2 = [-1, -8, 12, 13]$ and $A x^3 = [-13, -1, -8, 12]$, so

$$
\begin{aligned}
As &= Ax^2 - Ax^3 = [12, -7, 20, 1]\\
&= [12, 10, 3, 1] \pmod{17}.
\end{aligned}
$$

Then $t = As + e = [12, 11, 4, 0]$. Anyone may see $(A, t)$, and only the owner knows $s$.

**Encryption** of the message $m = [1, 0, 1, 1]$. Each bit becomes $\lceil 17/2 \rfloor = 9$ times itself, so $\mu = [9, 0, 9, 9]$. Let $y = [1, 0, 1, 0]$, which is $1 + x^2$, $e_1 = [1, 0, 1, 0]$ and $e_2 = [-1, 0, 0, -1]$. Then $Ay = A + Ax^2 = [11, 5, 13, 4]$ and $u = Ay + e_1 = [12, 5, 14, 4]$. Next $t x^2 = [-4, 0, 12, 11]$, so $ty = t + tx^2 = [8, 11, 16, 11]$ and

$$
\begin{aligned}
v &= ty + e_2 + \mu = [16, 11, 25, 19]\\
&= [16, 11, 8, 2] \pmod{17}.
\end{aligned}
$$

**Compression.** With $d_u = 4$, each coefficient of $u$ becomes $\lceil 16x/17 \rfloor \bmod 16$: 12 gives $\lceil 11.29 \rfloor = 11$, and 5, 14 and 4 give 5, 13 and 4, so $c_1 = [11, 5, 13, 4]$. With $d_v = 3$, each coefficient of $v$ becomes $\lceil 8x/17 \rfloor \bmod 8$: 16 gives $\lceil 7.53 \rfloor = 8$, which wraps to 0, and 11, 8 and 2 give 5, 4 and 1, so $c_2 = [0, 5, 4, 1]$. The ciphertext is $16 + 12 = 28$ bits, against $8 \times 5 = 40$ bits for eight uncompressed coefficients of 5 bits.

**Decryption.** Decompression gives $u' = \lceil 17 c_1 / 16 \rfloor = [12, 5, 14, 4]$, which equals $u$, and $v' = \lceil 17 c_2 / 8 \rfloor = [0, 11, 9, 2]$, which differs from $v$ by $c_v = [1, 0, 1, 0]$ (the first entry because $0 \equiv 17$, the third because $\lceil 8.5 \rfloor = 9$). For $s u' = u'x^2 - u'x^3$, the shifts are $u'x^2 = [-14, -4, 12, 5]$ and $u'x^3 = [-5, -14, -4, 12]$, whose difference is $[-9, 10, 16, -7] = [8, 10, 16, 10]$. So

$$
\begin{aligned}
w &= v' - su' = [-8, 1, -7, -8]\\
&= [9, 1, 10, 9] \pmod{17}.
\end{aligned}
$$

Now ask, for each coefficient, whether it is nearer 0 or nearer $17/2 = 8.5$ around the circle. 9 and 10 are near 8.5 and 1 is near 0, so the decrypted message is $[1, 0, 1, 1]$, the message that was sent.

**The noise.** By the formula, $ey - se_1 + e_2 = [-1, 1, 0, 0]$, the term with $c_u$ is 0 because $u' = u$, and $c_v = [1, 0, 1, 0]$, so $\varepsilon = [0, 1, 1, 0]$. Directly, $w - \mu = [0, 1, 1, 0]$, as it should be. The margin here is only $\lceil 17/4 \rfloor = 4$: $\mathrm{Compress}_1$ returns 1 on 5 to 12, so a noise of 4 would turn a 1 bit's 9 into 13 and decrypt it as 0.

The program reproduces every number above.

```python title="toy.py"
# The toy K-PKE: n = 4, q = 17, k = 1, d_u = 4, d_v = 3, on the chapter's numbers.
# For learning only: q = 17 is far too small to be secure.
Q, N, DU, DV = 17, 4, 4, 3


def mul(f, g):                      # product in Z_17[x]/(x^4 + 1)
    h = [0] * N
    for i in range(N):
        for j in range(N):
            sign = 1 if i + j < N else -1           # x^4 = -1
            h[(i + j) % N] = (h[(i + j) % N] + sign * f[i] * g[j]) % Q
    return h


def add(*ps): return [sum(c) % Q for c in zip(*ps)]
def comp(f, d): return [((x << (d + 1)) + Q) // (2 * Q) % (1 << d) for x in f]
def decomp(f, d): return [((Q * y << 1) + (1 << d)) >> (d + 1) for y in f]


A, s, e = [12, 13, 1, 8], [0, 0, 1, -1], [0, 1, 1, -1]
m, y, e1, e2 = [1, 0, 1, 1], [1, 0, 1, 0], [1, 0, 1, 0], [-1, 0, 0, -1]
t = add(mul(A, s), e)
u = add(mul(A, y), e1)
v = add(mul(t, y), e2, [9 * b for b in m])        # 9 = round(17/2)
c1, c2 = comp(u, DU), comp(v, DV)
u2, v2 = decomp(c1, DU), decomp(c2, DV)
w = add(v2, [-x for x in mul(s, u2)])
print("t =", t, " u =", u, " v =", v)
print("c1 =", c1, " c2 =", c2)
print("u' =", u2, " v' =", v2, " w =", w)
print("decrypted message:", comp(w, 1))
```

```text id="toy-out"
t = [12, 11, 4, 0]  u = [12, 5, 14, 4]  v = [16, 11, 8, 2]
c1 = [11, 5, 13, 4]  c2 = [0, 5, 4, 1]
u' = [12, 5, 14, 4]  v' = [0, 11, 9, 2]  w = [9, 1, 10, 9]
decrypted message: [1, 0, 1, 1]
```

The example was chosen so that it decrypts. With fresh random keys and noise the toy fails often, because a margin of 4 is small next to noise terms that reach 1 or 2 per coefficient and add up. Over many random trials it fails on about 1 encryption in 13. The rate depends on the message, from about 1 in 24 for all zeros to about 1 in 9 for all ones, because a 1 bit tolerates noise from $-4$ to $3$ while a 0 bit tolerates $-4$ to $4$. The toy with $q = 17$ is a device for following the algebra and has no security at all. The real parameters push the failure rate below $2^{-138}$.

<details><summary>Full program: how often the toy fails</summary>

```python title="toy_failures.py"
# How often the toy K-PKE (n = 4, q = 17, k = 1, eta = 1, d_u = 4, d_v = 3) fails.
# Every trial draws a fresh key and fresh encryption noise. For learning only.
import random

Q, N, DU, DV = 17, 4, 4, 3


def mul(f, g):                              # product in Z_17[x]/(x^4 + 1)
    h = [0] * N
    for i in range(N):
        for j in range(N):
            sign = 1 if i + j < N else -1
            h[(i + j) % N] = (h[(i + j) % N] + sign * f[i] * g[j]) % Q
    return h


def add(*ps): return [sum(c) % Q for c in zip(*ps)]
def comp(f, d): return [((x << (d + 1)) + Q) // (2 * Q) % (1 << d) for x in f]
def decomp(f, d): return [((Q * y << 1) + (1 << d)) >> (d + 1) for y in f]


rng = random.Random(2026)                   # fixed seed: the same run every time


def cbd1():                                 # CBD_1: one coin minus another
    return [rng.getrandbits(1) - rng.getrandbits(1) for _ in range(N)]


def trial(m):
    A = [rng.randrange(Q) for _ in range(N)]
    s, e, y, e1, e2 = cbd1(), cbd1(), cbd1(), cbd1(), cbd1()
    t = add(mul(A, s), e)
    u, v = add(mul(A, y), e1), add(mul(t, y), e2, [9 * b for b in m])
    u2, v2 = decomp(comp(u, DU), DU), decomp(comp(v, DV), DV)
    return comp(add(v2, [-x for x in mul(s, u2)]), 1) != m


T = 200000
for name, m in (("all zeros", [0, 0, 0, 0]), ("all ones", [1, 1, 1, 1])):
    f = sum(trial(m) for _ in range(T)) / T
    print(f"message {name:9s}: fails {f:.4f}, about 1 in {1 / f:.0f}")
f = sum(trial([rng.getrandbits(1) for _ in range(N)]) for _ in range(T)) / T
print(f"random messages  : fails {f:.4f}, about 1 in {1 / f:.0f}")
```

```text id="toy-failures-out"
message all zeros: fails 0.0409, about 1 in 24
message all ones : fails 0.1123, about 1 in 9
random messages  : fails 0.0782, about 1 in 13
```

</details>

<Quiz id="q8" />

## A last exercise: changing a ciphertext {#exercise}

An attacker intercepts the toy ciphertext $c_1 = [11, 5, 13, 4]$, $c_2 = [0, 5, 4, 1]$ and replaces $c_2$ by $[4, 5, 4, 1]$, leaving everything else alone. What message does the receiver decrypt?

> [!SOLUTION] Show solution
> 1. Only $v'_0$ changes. It becomes $\lceil 17 \cdot 4/8 \rfloor = \lceil 8.5 \rfloor = 9$ in place of 0, so the attacker has added 9, about $q/2$, to the first coefficient.
> 2. $u'$ is unchanged, so $su' = [8, 10, 16, 10]$ as before, and the new first coefficient of $w$ is $9 - 8 = 1$. The other coefficients stay $1, 10, 9$.
> 3. $\mathrm{Compress}_1$ maps 1 to 0, so the receiver reads $[0, 0, 1, 1]$:
> $$
> [1, 0, 1, 1] \to [0, 0, 1, 1].
> $$
> The first bit is flipped and the others survive.

Adding 4 to a coefficient of $c_2$ moves the matching coefficient of $v'$ halfway around the circle, so the attacker flips a chosen message bit without knowing the key. This property is called malleability. Combined with a server that decrypts whatever it receives and reacts to the result, it leads to the chosen-ciphertext attack that opens the [next chapter](/ml-kem-fo-transform-and-hybrids), where the Fujisaki-Okamoto transform turns K-PKE into ML-KEM.
