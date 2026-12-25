---
title: "BGV, BFV, CKKS and TFHE"
slug: "bgv-bfv-ckks-and-tfhe"
date: "2026-12-24"
updated: "2026-12-24"
description: "The four fully homomorphic encryption schemes in use today: BFV and BGV for exact integer arithmetic with key switching, modulus switching and batching, CKKS for approximate real numbers with rescaling and rotations, and TFHE, which bootstraps after every logic gate and can apply a lookup table while it does."
tags: [cryptography, homomorphic-encryption, fhe, ring-lwe, bgv, bfv, ckks, tfhe, batching, bootstrapping]
series: "cryptography"
series_order: 69
teaches: [crypto-fhe-ring, crypto-bfv, crypto-bgv, crypto-key-switching, crypto-modulus-switching, crypto-scale-invariance, crypto-fhe-batching, crypto-galois-rotations, crypto-ckks, crypto-ckks-encoding, crypto-ckks-rescaling, crypto-ckks-levels, crypto-rotate-and-sum, crypto-ind-cpa-d, crypto-noise-flooding, crypto-tfhe, crypto-gate-bootstrapping, crypto-programmable-bootstrapping, crypto-blind-rotation, crypto-slot-bootstrapping, crypto-bootstrapping-cost-model]
mentions: [qc-ring-lwe, qc-negacyclic-multiplication, qc-number-theoretic-transform, crypto-relinearization, crypto-bootstrapping, crypto-squashing, crypto-circular-security, crypto-ind-cpa, crypto-multiplicative-depth, crypto-fhe-noise-growth, crypto-fhe-libraries]
prerequisites: [homomorphic-encryption-and-bootstrapping, learning-with-errors, euler-fermat-and-the-crt, indistinguishability-and-unforgeability]
merged_from: []
---

The previous chapter ended with Gentry's blueprint: a noisy scheme that can evaluate its own decryption can refresh any ciphertext, and so it can compute for as long as it likes. The schemes in use today follow that blueprint but differ in what they encrypt and how they keep the noise in check. BGV and BFV compute exactly on integers modulo a small number $t$ and pack thousands of them into one ciphertext. CKKS computes on real numbers and treats the noise as rounding error. TFHE encrypts single bits or small integers and bootstraps after every logic gate, quickly enough that the depth of a circuit no longer limits it. All four rest on Ring-LWE, the same family of assumptions as the post-quantum standard ML-KEM.

The chapter builds a small version of each scheme in Python, in a ring of degree 8 (64 for TFHE) so that every coefficient can be printed. The toys are for learning: their parameters give no security at all, and real systems use a vetted library such as Microsoft SEAL, OpenFHE or TFHE-rs.

**Prerequisites:** [noise and bootstrapping](/homomorphic-encryption-and-bootstrapping#noise), [Ring-LWE and negacyclic multiplication](/learning-with-errors#ring-lwe), the [Chinese remainder theorem](/euler-fermat-and-the-crt#crt) and [IND-CPA](/indistinguishability-and-unforgeability#ind-cpa).

## The ring behind the schemes {#ring}

Gentry's 2009 scheme used ideal lattices and a long chain of extra steps. BGV and BFV, both from 2012, showed that a scheme built directly on Ring-LWE is simpler and far faster. They compute in the ring

$$
R = \mathbb{Z}[X]/(X^N + 1),
$$

the polynomials with integer coefficients in which $X^N$ is replaced by $-1$, so that every element has at most $N$ coefficients. $N$ is a power of two, typically 4096, 8192, 16384 or 32768. Reducing the coefficients modulo $q$ gives the ring $R_q$. Multiplying by $X$ moves every coefficient up one place, and the top coefficient wraps round to the constant term with its sign changed. With $N = 4$, for example, $X \cdot (1 + 2X + 3X^3) = -3 + X + 2X^2$.

> [!DEFINITION] Ring-LWE
> Fix a secret $s \in R_q$ with small coefficients. A Ring-LWE sample is a pair $(a,\ as + e)$ in which $a$ is uniform in $R_q$ and $e$ has small coefficients. The decision problem is to tell such pairs from pairs of uniform elements of $R_q$.

One sample carries $N$ noisy linear equations in the coefficients of $s$, one for each coefficient of $as + e$, so a single pair of polynomials does the work of $N$ rows of an LWE matrix. Two elements of $R_q$ are multiplied with the number-theoretic transform in on the order of $N \log_2 N$ steps, which is 49,152 for $N = 4096$, compared with $N^2 = 16{,}777{,}216$ for the schoolbook method. That speed is where the practical efficiency of all four schemes comes from.

The ring gives the problem extra structure, and structure could in principle help an attacker. Since Ring-LWE was introduced in 2010, nobody has found a way to exploit it for these power-of-two rings at the sizes FHE uses; the known attacks on ideal lattices do not carry over to Ring-LWE at such parameters.

## BFV: the message in the top bits {#bfv}

BFV, from Fan and Vercauteren, refines a scale-invariant scheme by Brakerski. Its plaintexts are polynomials in $R_t$, with coefficients modulo a plaintext modulus $t$ much smaller than $q$, and each ciphertext consists of two polynomials $(c_0, c_1)$ of $R_q$ with

$$
\begin{aligned}
c_0 + c_1 s &= \Delta m + e \pmod q,\\
\Delta &= \lfloor q/t \rfloor .
\end{aligned}
$$

The message is multiplied by $\Delta$, which lifts it into the top bits of each coefficient, and the noise $e$ sits in the low bits (Figure 1). To decrypt, compute $c_0 + c_1 s \bmod q$, scale by $t/q$ and round:

$$
m = \left\lfloor \tfrac{t}{q}\,(c_0 + c_1 s \bmod q) \right\rceil \bmod t .
$$

With friendly numbers $q = 1000$ and $t = 10$, so $\Delta = 100$, a message 7 with noise 23 gives 723, which scales to 7.23 and rounds to 7. With noise 60 the value is 760, which rounds to 8. Decryption is correct exactly when every coefficient of the noise satisfies $|e| < \Delta/2$, here 50. Past that bound the rounding lands on the wrong multiple of $\Delta$, and nothing flags the error: 8 is a perfectly valid plaintext.

![Two bars, each one coefficient of c0 plus c1 s modulo q, most significant bits on the left. BFV: Delta times m in the top bits, free space, the noise e in the low bits; decrypt by multiplying by t over q and rounding. BGV: free top bits, the noise times t, and the message m in the lowest bits; decrypt by centring and reducing mod t.](figures/placement.svg)

*Figure 1. BFV keeps the message above the noise; BGV keeps it below.*

**Addition** adds the pairs component by component. The result decrypts to $m + m'$ with noise $e + e'$, and it costs one polynomial addition modulo $q$ per component, so additions are nearly free.

**Multiplication** multiplies the two expressions $c_0 + c_1 s$ and $c_0' + c_1' s$ as polynomials in $s$. The product has three parts,

$$
\begin{aligned}
d_0 &= c_0 c_0', \qquad d_1 = c_0 c_1' + c_1 c_0', \\
d_2 &= c_1 c_1',
\end{aligned}
$$

with $d_0 + d_1 s + d_2 s^2 \approx \Delta^2 m m'$. Multiplying each $d_i$ by $t/q$ and rounding brings the scale back to $\Delta m m'$. The noise grows by a factor on the order of $t$ times the ring expansion factor, which is about $N$. The program below squares an encryption of 3 again and again with $t = 17$, $q = 2^{40}$ and $N = 8$, and prints the noise in bits after each step.

```python id="bfv-core"
def enc(m):                                         # c0 + c1*s = D*m + e (mod q)
    a, e = uniform(q), small()
    return [(-x + y + D * z) % q for x, y, z in zip(mul(a, s), e, m)], a


def phase(c):
    return add(c[0], mul(c[1], s, q), q)


def dec(c):                                         # round(t * phase / q) mod t
    return [(2 * t * x + q) // (2 * q) % t for x in phase(c)]


def square(c):                                      # tensor, scale by t/q, relinearize
    c0, c1 = centre(c[0], q), centre(c[1], q)
    d = [mul(c0, c0), [2 * x for x in mul(c0, c1)], mul(c1, c1)]
    d0, d1, d2 = [[(2 * t * x + q) // (2 * q) % q for x in p] for p in d]
    r0, r1 = switch(d2, rlk, q, w)
    return add(d0, r0, q), add(d1, r1, q)
```

```text output-of="bfv"
D = 64677154575, budget D/2 = 2^34.9
step 0: noise < 2^ 2, m =  3, decrypts to  3  correct
step 1: noise < 2^13, m =  9, decrypts to  9  correct
step 2: noise < 2^19, m = 13, decrypts to 13  correct
step 3: noise < 2^25, m = 16, decrypts to 16  correct
step 4: noise < 2^32, m =  1, decrypts to  1  correct
step 5: noise < 2^38, m =  1, decrypts to  0  WRONG
step 6: noise < 2^39, m =  1, decrypts to  4  WRONG
```

The values follow $3, 9, 81 \bmod 17 = 13, 16, 1$. After the first squaring, which also adds the noise of relinearization, each squaring adds about 6 bits of noise, in line with growth by a factor on the order of $tN = 136$. Four squarings fit under the budget of $2^{34.9}$. The fifth pushes the noise past it, and the ciphertext decrypts to 0 and then to 4 instead of 1, with no sign that anything went wrong.

<details><summary>Full program: the shared ring helper and the BFV toy</summary>

```python title="rlwe.py"
# Shared toy pieces for BFV, BGV and CKKS: polynomials in Z_q[X]/(X^N + 1), small random
# polynomials, key switching and Galois automorphisms. For learning only: N = 8 and these moduli
# are far too small to be secure; real systems use a vetted library such as SEAL or OpenFHE.
import random

N = 8                                    # ring degree (real schemes use 4096 to 32768)
rng = random.Random(2026)                # fixed seed, so every run prints the same numbers


def mul(a, b, q=None):                   # product with X^N = -1; reduced mod q when q is given
    r = [0] * N
    for i, x in enumerate(a):
        for j, y in enumerate(b):
            if i + j < N:
                r[i + j] += x * y
            else:
                r[i + j - N] -= x * y
    return [c % q for c in r] if q else r


def add(a, b, q):
    return [(x + y) % q for x, y in zip(a, b)]


def centre(a, q):                        # representatives in (-q/2, q/2]
    return [x % q - q if x % q > q // 2 else x % q for x in a]


def ternary():                           # secret keys: coefficients in {-1, 0, 1}
    return [rng.randint(-1, 1) for _ in range(N)]


def small():                             # noise: coefficients in {-2, ..., 2}
    return [rng.randint(-2, 2) for _ in range(N)]


def uniform(q):
    return [rng.randrange(q) for _ in range(N)]


def bits(a, q):                          # bit length of the largest |coefficient|
    return max(abs(x) for x in centre(a, q)).bit_length()


def digits(a, q, w):                     # a = sum of d_i * w^i with digits d_i in [0, w)
    a, out = [x % q for x in a], []
    while w ** len(out) < q:
        out.append([x % w for x in a])
        a = [x // w for x in a]
    return out


def ksk(s_from, s, q, w, t=1):           # pairs (b_i, a_i) with b_i + a_i*s = w^i*s_from + t*e_i
    keys, i = [], 0
    while w ** i < q:
        a, e = uniform(q), small()
        b = [(-x + t * y + w ** i * z) % q for x, y, z in zip(mul(a, s), e, s_from)]
        keys.append((b, a))
        i += 1
    return keys


def switch(c, keys, q, w):               # c meant for s_from -> a pair (c0, c1) for s
    c0, c1 = [0] * N, [0] * N
    for d, (b, a) in zip(digits(c, q, w), keys):
        c0, c1 = add(c0, mul(d, b, q), q), add(c1, mul(d, a, q), q)
    return c0, c1


def galois(a, k, q):                     # a(X) -> a(X^k) for odd k, reduced with X^N = -1
    r = [0] * N
    for i, x in enumerate(a):
        j = i * k % (2 * N)
        if j < N:
            r[j] = (r[j] + x) % q
        else:
            r[j - N] = (r[j - N] - x) % q
    return r
```

```python title="bfv.py"
# Toy BFV: the message sits in the top bits, scaled by D = floor(q/t). We square an encryption
# of 3 again and again and watch the noise approach its budget D/2. For learning only.
from math import log2
from rlwe import N, mul, add, centre, ternary, small, uniform, bits, ksk, switch

t, q, w = 17, 2 ** 40, 2 ** 10
D = q // t
s = ternary()
rlk = ksk(mul(s, s), s, q, w)                       # relinearization key: pieces of s^2


def enc(m):                                         # c0 + c1*s = D*m + e (mod q)
    a, e = uniform(q), small()
    return [(-x + y + D * z) % q for x, y, z in zip(mul(a, s), e, m)], a


def phase(c):
    return add(c[0], mul(c[1], s, q), q)


def dec(c):                                         # round(t * phase / q) mod t
    return [(2 * t * x + q) // (2 * q) % t for x in phase(c)]


def square(c):                                      # tensor, scale by t/q, relinearize
    c0, c1 = centre(c[0], q), centre(c[1], q)
    d = [mul(c0, c0), [2 * x for x in mul(c0, c1)], mul(c1, c1)]
    d0, d1, d2 = [[(2 * t * x + q) // (2 * q) % q for x in p] for p in d]
    r0, r1 = switch(d2, rlk, q, w)
    return add(d0, r0, q), add(d1, r1, q)


m = [3] + [0] * (N - 1)
c = enc(m)
print(f"D = {D}, budget D/2 = 2^{log2(D / 2):.1f}")
for step in range(7):
    e = [(x - D * y) % q for x, y in zip(phase(c), m)]
    got = dec(c)
    ok = "correct" if got == m else "WRONG"
    print(f"step {step}: noise < 2^{bits(e, q):2}, m = {m[0]:2}, decrypts to {got[0]:2}  {ok}")
    c, m = square(c), [x % t for x in mul(m, m)]
```

</details>

<Quiz id="q1" />

## Relinearization is key switching {#key-switching}

The product $(d_0, d_1, d_2)$ decrypts with $s^2$ as well as $s$. The previous chapter's [relinearization](/homomorphic-encryption-and-bootstrapping#multiplication) turns it back into a pair, and in the ring it takes this form. The server holds an **evaluation key**, a list of encryptions of pieces of $s^2$ under $s$. Write $d_2$ in base $w$ as $d_2 = \sum_i D_i w^i$, where every digit polynomial $D_i$ has coefficients below $w$. The $i$-th key is a pair $(b_i, a_i)$ with $b_i + a_i s = w^i s^2 + e_i$. Then

$$
\begin{aligned}
c_0' &= d_0 + \textstyle\sum_i D_i b_i,\\
c_1' &= d_1 + \textstyle\sum_i D_i a_i
\end{aligned}
$$

satisfies $c_0' + c_1' s = d_0 + d_1 s + d_2 s^2 + \sum_i D_i e_i$, a pair that encrypts $mm'$ under $s$. Small digits keep the added noise $\sum_i D_i e_i$ small. The toy uses $w = 2^{10}$, so $q = 2^{40}$ splits into 4 digits.

Nothing in this step depends on $s^2$ being the square of the key. Replace $s^2$ by any other key $s'$ and the same keys and the same sum turn a ciphertext that decrypts under $s'$ into one that decrypts under $s$. That general operation is **key switching**, and relinearization is the case $s' = s^2$. The [batching](#batching) section uses it again with $s' = s(X^k)$ to move values between slots.

Three remarks complete the picture. The evaluation key encrypts a function of the secret key under that same key, a circular-style statement, which is one more reason FHE has to assume circular security. Without key switching, every multiplication would add components (a product of two triples has five), while with it a ciphertext stays at two polynomials, at the price of the stored key. And relinearization fixes the size of a ciphertext only; it adds a little noise and removes none.

## BGV and modulus switching {#bgv}

BGV, from Brakerski, Gentry and Vaikuntanathan, puts the message at the other end. A ciphertext satisfies

$$
c_0 + c_1 s = m + t e \pmod q ,
$$

so the message occupies the lowest digits in base $t$ and the noise, multiplied by $t$, sits above it (Figure 1). To decrypt, compute $c_0 + c_1 s$, take the representative in $(-q/2, q/2]$ and reduce it modulo $t$; the factor $t$ makes the noise vanish. This is correct as long as $|m + te| < q/2$.

Multiplication works as in BFV, without the rescaling by $t/q$, and the product's noise is roughly the product of the two noises, so its size in bits roughly doubles each time. BGV controls that growth with **modulus switching**. Replace $q$ by a smaller modulus $q'$, and each coefficient $c$ by the integer nearest $(q'/q)\,c$ that is congruent to $c$ modulo $t$. The new pair encrypts the same $m$ modulo $q'$, and its noise is the old noise times $q'/q$, plus a small rounding term on the order of $t$ times the size of $s$.

The ratio of noise to modulus stays about the same, so switching on its own gains nothing. The gain shows at the next multiplication, which multiplies absolute noises: a noise of $2^{13}$ squares to about $2^{26}$, while the same noise switched down to $2^5$ squares to about $2^{10}$. The toy squares an encryption of 3 four times, once at a fixed modulus of 61 bits and once dropping a prime just above $2^{12}$ after each squaring; its switching function is six lines, in the full program below.

```text output-of="bgv"
at a fixed 61-bit modulus
  after 0 squarings: q has 61 bits, noise < 2^ 6  correct
  after 1 squaring: q has 61 bits, noise < 2^13  correct
  after 2 squarings: q has 61 bits, noise < 2^27  correct
  after 3 squarings: q has 61 bits, noise < 2^55  correct
  after 4 squarings: q has 61 bits, noise < 2^60  WRONG
with modulus switching
  after 0 squarings: q has 61 bits, noise < 2^ 6  correct
  after 1 squaring: q has 49 bits, noise < 2^ 5  correct
  after 2 squarings: q has 37 bits, noise < 2^ 6  correct
  after 3 squarings: q has 25 bits, noise < 2^ 5  correct
  after 4 squarings: q has 13 bits, noise < 2^ 6  correct
```

At the fixed modulus the noise goes 6, 13, 27, 55 bits and the fourth squaring fails. With switching the noise stays near 6 bits and the modulus loses 12 bits per level, and all four squarings decrypt correctly. Modulus switching turns exponential noise growth into a linear use of modulus bits, about one prime per multiplication.

> [!DEEPER] Going deeper: why the switched ciphertext keeps the message
> Let $p = q/q'$ be the prime that is dropped, with $p \equiv 1 \pmod t$, as the toy chooses its primes. For each coefficient $x$ the program picks $d \equiv -x \pmod p$ with $d \equiv 0 \pmod t$ and $|d| \le tp/2$, and replaces $x$ by $(x + d)/p$, an integer. Write $c_0 + c_1 s = v + kq$ for the phase $v = m + te$. Dividing the whole equation by $p$ gives
> $$
> c_0' + c_1' s = \frac{v + d_0 + d_1 s}{p} + kq' ,
> $$
> so the new phase is $(v + d_0 + d_1 s)/p$. It is congruent to $v$ modulo $t$, because the $d_i$ are multiples of $t$ and $p \equiv 1 \pmod t$, and its size is $|v|/p$ plus at most $(t/2)(1 + \|s\|_1)$. With $t = 17$ and a ternary $s$ of degree 8 that last term is a few dozen, which is the floor of about 6 bits the program prints.

<details><summary>Full program: the BGV toy</summary>

```python title="bgv.py"
# Toy BGV: the message sits in the low bits (c0 + c1*s = m + t*e mod q). We square an encryption
# of 3 four times, once at a fixed 61-bit modulus and once switching down a prime just above 2^12
# after each squaring, and print the noise in bits. For learning only.
from rlwe import N, mul, add, centre, ternary, small, uniform, bits, ksk, switch

t, w = 17, 2 ** 4
primes = [p for p in range(4098, 6000, 17) if all(p % d for d in range(2, 78))][:5]
s = ternary()


def enc(m, q):
    a, e = uniform(q), small()
    return [(-x + t * y + z) % q for x, y, z in zip(mul(a, s), e, m)], a, q


def phase(c):
    return centre(add(c[0], mul(c[1], s, c[2]), c[2]), c[2])


def square(c, rlk):
    c0, c1, q = c
    r0, r1 = switch(mul(c1, c1, q), rlk[q], q, w)
    return add(mul(c0, c0, q), r0, q), add([2 * x for x in mul(c0, c1, q)], r1, q), q


def mod_switch(c, p):                               # divide by p, keep every value mod t
    q, tinv = c[2] // p, pow(t, -1, p)
    def down(x):
        d = t * centre([-x * tinv], p)[0]           # d = -x (mod p) and d = 0 (mod t)
        return (x + d) // p % q
    return [down(x) for x in c[0]], [down(x) for x in c[1]], q


mods = [1]
for p in primes:
    mods.append(mods[-1] * p)                       # q_1 = p_1, ..., q_5 = p_1 ... p_5
mods = mods[1:]
rlk = {q: ksk(mul(s, s), s, q, w, t) for q in mods}
for switching in (False, True):
    print("with modulus switching" if switching else "at a fixed 61-bit modulus")
    m = [3] + [0] * (N - 1)
    c = enc(m, mods[-1])
    for k in range(5):
        v = phase(c)
        ok = "correct" if [x % t for x in v] == m else "WRONG"
        print(f"  after {k} squaring{'' if k == 1 else 's'}: q has {c[2].bit_length()} bits, noise < 2^{bits(v, c[2]):2}  {ok}")
        if k < 4:
            c, m = square(c, rlk), [x % t for x in mul(m, m)]
            if switching:
                c = mod_switch(c, primes[4 - k])
```

</details>

**BFV against BGV.** BFV builds the factor $\Delta$ into the ciphertext, so the noise relative to $\Delta$ grows by about the same factor at every multiplication, whatever the level. It needs no explicit modulus switching, and this independence from the scale is what the term scale invariant refers to. The two schemes are equivalent up to a change of representation and have similar power and performance: BFV is simpler to implement, and BGV's modulus switching is attractive for long computations. SEAL, OpenFHE and Lattigo offer both.

<Quiz id="q2" />

## Batching: thousands of values in one ciphertext {#batching}

An encryption of the number 3 uses one coefficient of a ciphertext that has thousands. Smart and Vercauteren showed how to fill all of them. Suppose $t$ is prime and $t \equiv 1 \pmod{2N}$. Then $X^N + 1$ has $N$ distinct roots $r_1, \dots, r_N$ modulo $t$ and splits into linear factors, and the Chinese remainder theorem gives a ring isomorphism

$$
R_t \;\cong\; \mathbb{Z}_t^N, \qquad m \mapsto \bigl(m(r_1), \dots, m(r_N)\bigr).
$$

Adding or multiplying two polynomials adds or multiplies their values at each root, so one homomorphic operation acts on $N$ numbers at once, slot by slot. This is the number-theoretic transform again, used here on the plaintext.

The small case is $t = 17$ and $N = 8$, since $17 \equiv 1 \pmod{16}$. The number 3 has order 16 modulo 17, so the roots of $X^8 + 1$ are its odd powers. The program encodes two vectors, multiplies the polynomials, applies two automorphisms, and then checks the realistic case.

```python title="batching.py"
# Batching with t = 17 and N = 8: one polynomial holds 8 slots. Then the same count for
# N = 4096 and t = 65537. For learning only.
from rlwe import N, mul, galois

t, z = 17, 3                                        # 3 has order 16 = 2N modulo 17
exps = [pow(3, j, 16) * sign % 16 for sign in (1, -1) for j in range(4)]   # 1 3 9 11 | 15 13 7 5
roots = [pow(z, e, t) for e in exps]                # the 8 roots of X^8 + 1 mod 17

def decode(m):                                      # slot i holds m evaluated at roots[i]
    return [sum(c * pow(r, k, t) for k, c in enumerate(m)) % t for r in roots]

def encode(v):                                      # interpolation: m_k = (1/N) sum v_e z^(-e*k)
    inv = pow(N, -1, t)
    return [inv * sum(x * pow(z, -e * k, t) for e, x in zip(exps, v)) % t for k in range(N)]

a, b = encode([1, 2, 3, 4, 5, 6, 7, 8]), encode([2, 2, 2, 2, 3, 3, 3, 3])
print("roots:     ", roots)
print("a * b      ", decode(mul(a, b, t)))
print("X -> X^3   ", decode(galois(a, 3, t)))
print("X -> X^15  ", decode(galois(a, 15, t)))
T, n = 65537, 4096                                  # 65536 = 8 * 2n, so 65537 = 1 mod 2n
r = pow(3, (T - 1) // (2 * n), T)                   # an element of order 2n = 8192
big = {pow(r, 2 * k + 1, T) for k in range(n)}
print(len(big), "distinct roots of X^4096 + 1 mod 65537:", all(pow(x, n, T) == T - 1 for x in big))
```

```text output-of="batching"
roots:      [3, 10, 14, 7, 6, 12, 11, 5]
a * b       [2, 4, 6, 8, 15, 1, 4, 7]
X -> X^3    [2, 3, 4, 1, 6, 7, 8, 5]
X -> X^15   [5, 6, 7, 8, 1, 2, 3, 4]
4096 distinct roots of X^4096 + 1 mod 65537: True
```

The product is the slot-wise product modulo 17: $5 \cdot 3 = 15$, $6 \cdot 3 = 18 \equiv 1$. For a real parameter set take $N = 4096$ and $t = 65537 = 2^{16} + 1$. Since $65536 = 8 \cdot 8192$, $t \equiv 1 \pmod{2N}$, and the program finds 4096 distinct roots, each with $r^{4096} \equiv -1$. One ciphertext then holds 4096 values, and using it for a single number wastes a factor of thousands. A $t$ that is not $1$ modulo $2N$ still allows batching, but with fewer, larger slots.

![A polynomial a with coefficients mod 17 is evaluated at the 8 roots of X to the 8 plus 1. The values form two rows of four slots: 1, 2, 3, 4 at the roots 3, 10, 14, 7, and 5, 6, 7, 8 at the roots 6, 12, 11, 5. Bottom left, X to X cubed gives 2, 3, 4, 1 and 6, 7, 8, 5: each row rotates. Bottom right, X to X to the 15 gives 5, 6, 7, 8 and 1, 2, 3, 4: the rows swap.](figures/batching.svg)

*Figure 2. Eight slots in one polynomial, and the two automorphisms that move them.*

**Rotations.** Slot-wise operations never mix slots, and a dot product needs values from different slots. Movement comes from the **Galois automorphisms** $X \mapsto X^k$ for odd $k$, which send $m(X)$ to $m(X^k)$ and permute the roots, and with them the slots. Applied to a ciphertext, $(c_0(X^k), c_1(X^k))$ decrypts under the key $s(X^k)$, and key switching brings it back to $s$. The slots form a matrix of 2 rows of $N/2$: in the example $X \mapsto X^3$ rotates each row by one place and $X \mapsto X^{15}$, which is $X \mapsto X^{2N-1}$, swaps the rows (Figure 2). There is no single cyclic shift over all $N$ slots, which is why SEAL offers row rotations and column rotations as separate operations.

<Quiz id="q3" />

## CKKS: arithmetic on approximate numbers {#ckks}

Data scientists work with real numbers, and integers modulo $t$ are an awkward fit. CKKS, introduced in 2017 by Cheon, Kim, Kim and Song, takes a different view of the noise: it becomes part of the approximation error. An encryption of $m$ decrypts to $m + e$ with $e$ small, much as a floating-point unit returns a correctly rounded result rather than the exact one. Machine-learning inputs are noisy anyway, and CKKS is today the main scheme for neural-network inference on encrypted data. It uses the same Ring-LWE ciphertexts as BFV; only the plaintext space is continuous.

**Encoding.** A vector of $N/2$ complex numbers (real numbers are the special case) becomes one polynomial. Choose the polynomial with real coefficients whose values at the primitive $2N$-th roots of unity $\zeta^{5^j}$ are the vector's entries, and whose values at the conjugate roots are their conjugates. This **canonical embedding** is the complex analogue of the batching map. Multiplying the coefficients by a **scale** $\Delta$ and rounding them to integers gives a plaintext in $R$; $\Delta$ sets the precision and is often $2^{40}$.

**Rescaling.** With a friendly scale $\Delta = 1000$, the numbers 1.5 and 2.25 are stored as 1500 and 2250, and their product $3{,}375{,}000$ carries scale $10^6$. Dividing by 1000 gives 3375 at scale 1000, which reads as 3.375. CKKS does this under encryption: after every multiplication it divides the ciphertext by a number close to $\Delta$ and moves to a smaller modulus. It is BGV's modulus switching, reinterpreted as precision control.

**Levels.** The modulus is a product $q_L = q_0 p_1 \cdots p_L$ of primes chosen at key generation, and each rescaling removes one prime. A ciphertext with $\ell$ primes left is at level $\ell$, and a circuit of multiplicative depth $L$ needs at least $L + 1$ moduli in the chain, because the bottom one must still hold the final result. In SEAL, $N = 16384$ allows at most 438 bits of modulus in total, special key-switching prime included. With $\Delta = 2^{40}$ a typical chain is a 60-bit prime, seven 40-bit primes and a 60-bit special prime: the two 60-bit ends leave $438 - 120 = 318$ bits, and $318/40 = 7.95$, so there is room for 7 middle primes and 7 rescalings.

The chain is fixed when the keys are made, so the level budget is public and static, and the library refuses to go below the last level and reports it. BFV noise overflow, by contrast, is silent. Bootstrapping is needed only when a circuit is deeper than the level budget, and many CKKS applications are designed to stay within it, so they never bootstrap.

The toy uses $N = 8$ (4 slots), scale $2^{30}$, a 40-bit base modulus and two primes just below $2^{30}$. It multiplies two encrypted vectors, rescales, sums the slots with rotations, and then tries to rescale past the bottom of the chain. Rescaling rounds every coefficient of both polynomials to the nearest multiple of the top prime and divides; a rotation applies $X \mapsto X^k$ to both polynomials and key-switches the result back to $s$.

```text output-of="ckks"
x * y slot by slot:  0.75000000  8.00000001 -1.00000000 -2.99999999
exact:               0.75000000  8.00000000 -1.00000000 -3.00000000
scale after rescaling: 2^30 * 1.000000033
dot product in slot 0: 4.749986 (exact 4.75)
rescaling twice more: no levels left: the modulus chain is used up
```

The products agree with the exact values to about eight decimal places, and the last printed digits are off in some slots. The scale after rescaling is not exactly $2^{30}$ either, because the program divided by the prime $2^{30} - 35$, so it drifts by a factor $1 + 35/2^{30}$. Libraries track the drift. The dot product carries the extra noise of two key switches and is still correct to four decimal places.

**Dot products.** To compute $\langle u, v\rangle$ for $u, v \in \mathbb{R}^{N/2}$, multiply slot by slot, then rotate by half the slots and add, rotate by a quarter and add, and so on down to one slot (Figure 3). After $\log_2(N/2)$ rotate-and-add steps every slot, slot 0 included, holds the sum plus a small error. With $N = 16384$ there are 8192 slots, so a dot product costs one multiplication, 13 rotations and 13 additions. This pattern is the basic building block of encrypted neural-network inference.

![Four rows of eight slots. The products 1 to 8; after rotating by 4 slots and adding, 6, 8, 10, 12, 6, 8, 10, 12; after rotating by 2 and adding, 16, 20 repeated; after rotating by 1 and adding, 36 in every slot.](figures/rotate-sum.svg)

*Figure 3. Rotate and add: three steps sum eight slots.*

<details><summary>Full program: the CKKS toy</summary>

```python title="ckks.py"
# Toy CKKS with N = 8, so 4 complex slots. Encode two vectors at scale 2^30, encrypt, multiply,
# relinearize, rescale, then add up the slots with two rotations. For learning only.
import cmath
from rlwe import N, mul, add, centre, ternary, small, uniform, ksk, switch, galois

w = 2 ** 10
odd = range(2 ** 30 - 1, 2 ** 30 - 200, -2)
p1, p2 = [p for p in odd if all(p % d for d in range(3, 2 ** 15, 2))][:2]   # primes below 2^30
chain = [2 ** 40, 2 ** 40 * p2, 2 ** 40 * p2 * p1]  # levels 0, 1, 2
Q = chain[-1]
s = ternary()
zeta = cmath.exp(1j * cmath.pi / N)                # a primitive 2N-th root of unity
slot_exp = [pow(5, j, 2 * N) for j in range(N // 2)]   # slot j sits at zeta^(5^j)


def encode(z, scale):                              # values at the 2N-th roots -> real polynomial
    vals = {e: v for e, v in zip(slot_exp, z)}
    vals.update({2 * N - e: v.conjugate() for e, v in zip(slot_exp, z)})
    return [round(scale * sum(v * zeta ** (-e * k) for e, v in vals.items()).real / N)
            for k in range(N)]


def decode(m, scale):
    return [sum(c * zeta ** (e * k) for k, c in enumerate(m)) / scale for e in slot_exp]


def enc(z, scale):                                 # c0 + c1*s = m + e (mod Q)
    a, e, m = uniform(Q), small(), encode(z, scale)
    return [(-x + y + u) % Q for x, y, u in zip(mul(a, s), e, m)], a, Q, scale


def dec(c):
    c0, c1, q, scale = c
    return decode(centre(add(c0, mul(c1, s, q), q), q), scale)


rlk = ksk(mul(s, s), s, Q, w)
rot = {k: ksk(galois(s, k, Q), s, Q, w) for k in (5, 25 % (2 * N))}


def multiply(c, d):                                # tensor and relinearize: scale becomes scale^2
    q = c[2]
    r0, r1 = switch(mul(c[1], d[1], q), rlk, q, w)
    d1 = add(mul(c[0], d[1], q), mul(c[1], d[0], q), q)
    return add(mul(c[0], d[0], q), r0, q), add(d1, r1, q), q, c[3] * d[3]


def rescale(c):                                    # divide by the top prime, drop one level
    level = chain.index(c[2])
    if level == 0:
        raise ValueError("no levels left: the modulus chain is used up")
    p = c[2] // chain[level - 1]
    down = lambda a: [(2 * x + p) // (2 * p) % chain[level - 1] for x in centre(a, c[2])]
    return down(c[0]), down(c[1]), chain[level - 1], c[3] / p


def rotate(c, k):                                  # X -> X^k moves every slot; key switch back to s
    c0, c1, q, scale = c
    r0, r1 = switch(galois(c1, k, q), rot[k], q, w)
    return add(galois(c0, k, q), r0, q), r1, q, scale


def addc(c, d):
    return add(c[0], d[0], c[2]), add(c[1], d[1], c[2]), c[2], c[3]


x, y = [1.5, 2.0, -0.5, 3.0], [0.5, 4.0, 2.0, -1.0]
prod = rescale(multiply(enc(x, 2 ** 30), enc(y, 2 ** 30)))
print("x * y slot by slot:", " ".join(f"{v.real:11.8f}" for v in dec(prod)))
print("exact:             ", " ".join(f"{a * b:11.8f}" for a, b in zip(x, y)))
print(f"scale after rescaling: 2^30 * {prod[3] / 2 ** 30:.9f}")
tot = addc(prod, rotate(prod, 9))                  # rotate by 2 slots, add
tot = addc(tot, rotate(tot, 5))                    # rotate by 1 slot, add
print(f"dot product in slot 0: {dec(tot)[0].real:.6f} (exact {sum(a * b for a, b in zip(x, y))})")
try:
    rescale(rescale(prod))
except ValueError as err:
    print("rescaling twice more:", err)
```

</details>

<Quiz id="q4" />

## When decryptions are published {#ind-cpa-d}

IND-CPA lets the attacker see ciphertexts and nothing else. Real applications often send decrypted results back out, and in 2021 Li and Micciancio showed what that costs CKKS. A CKKS decryption returns $m + e$, essentially the exact value of $c_0 + c_1 s$, and anyone who sees it together with the ciphertext $(c_0, c_1)$ learns a linear equation in the secret key, $c_1 s = (m + e) - c_0$. A few such equations reveal $s$. The decryption itself is the leak, because with an approximate scheme the noise is part of the output.

They defined the notion that captures this. **IND-CPA^D** is IND-CPA with one more oracle, which returns the decryption of any ciphertext the attacker obtained by honestly evaluating a circuit. CKKS does not meet it. The fix is **noise flooding**: before a decrypted value is released, add fresh noise large enough to hide $e$. OpenFHE provides a decryption mode with provable flooding, which needs a separate pass to estimate the noise; its default mode adds a fixed amount. Flooding with less than the worst-case noise can still be attacked, as Guo and coauthors showed in 2024. The same year two groups showed that IND-CPA^D attacks also reach the "exact" schemes BFV, BGV and TFHE in implementations whose probability of a decryption failure is not negligible: each failure observed by the attacker leaks information about the key.

With homomorphic encryption, what happens to decrypted outputs is part of the attack surface. Either flood them with enough noise or restrict who sees them, and do not use CKKS where a result must match exactly, such as a ledger balance or a threshold test right at the boundary.

<Quiz id="q5" />

## TFHE: a bootstrap after every logic gate {#tfhe}

BGV, BFV and CKKS make the operations between bootstraps cheap and bootstrap as rarely as possible. TFHE takes the opposite route: it makes bootstrapping fast and runs it after every logic gate. Chillotti, Gama, Georgieva and Izabachène introduced it in 2016 in a paper titled "Faster Fully Homomorphic Encryption: Bootstrapping in less than 0.1 Seconds"; the name TFHE, "Fast Fully Homomorphic Encryption over the Torus", belongs to their library and to the journal version of 2020. It builds on FHEW, by Ducas and Micciancio (2015), which bootstrapped in about half a second.

A TFHE ciphertext is a plain LWE sample $(\mathbf{a}, b)$ with $b = \langle \mathbf{a}, \mathbf{s}\rangle + \Delta m + e$, computed modulo $2^{32}$, which stands for the real numbers modulo 1 (the torus) at 32-bit precision. The message is a bit or a small integer in the top bits, as in BFV. A NAND, AND, OR or XOR is a cheap linear combination of the input ciphertexts followed by one bootstrap, and the bootstrap's output noise does not depend on the input noise. Circuits can therefore be as deep as needed. Each ciphertext holds a single bit or small integer and there is no batching, so long arithmetic is much slower than in BFV. TFHE is the better choice for wide, shallow circuits, comparisons, encrypted control flow, private database queries and anything where one answer must come back quickly.

## Programmable bootstrapping {#pbs}

TFHE's bootstrap runs in four steps (Figure 4).

1. **Modulus switching.** Each entry of $(\mathbf{a}, b)$ is scaled from modulus $2^{32}$ down to $2N$ and rounded. The phase $\varphi = b - \langle \mathbf{a}, \mathbf{s}\rangle$ becomes an integer modulo $2N$ that still identifies the message.
2. **Blind rotation.** Start from a **test polynomial** $v(X)$ of degree below $N$ and multiply it by $X^{-b}$, then by $X^{a_i s_i}$ for each key bit $s_i$. The server does not know $s_i$; the **bootstrapping key** holds an encryption of each $s_i$ in a form (GGSW) that lets it multiply by $X^{a_i}$ or by 1 under encryption. The result is a ring ciphertext of $X^{-\varphi}\, v(X)$.
3. **Sample extraction.** For $0 \le \varphi < N$ the constant coefficient of $X^{-\varphi} v(X)$ is $v_\varphi$, and reading it off gives an LWE ciphertext of that coefficient under a longer key.
4. **Key switching** returns it to the original short key.

The coefficients of $v$ are free to choose. Fill coefficient $i$ with $f(m)$ for every $i$ in the range of phases that belongs to message $m$, and the bootstrap returns a fresh encryption of $f(m)$ for any function $f: \mathbb{Z}_p \to \mathbb{Z}_p$ with small $p$, at the same cost as a plain refresh. This is **programmable bootstrapping**, described by Chillotti, Joye and Paillier in 2021. A logic gate is then one programmable bootstrap of the sum of its inputs: for NAND the sum $x + y$ is 0, 1 or 2, and the table gives 1, 1, 0.

![A vertical flow: an LWE ciphertext (a, b) of m mod 2 to the 32; switch the modulus to 2N = 128; the phase is an integer mod 128; blind rotation with the bootstrapping key acts on the table polynomial of N = 64 coefficients, four boxes of 16 holding f(0) to f(3); sample extraction takes the constant coefficient f(m) times D; key switching gives a fresh LWE ciphertext of f(m).](figures/pbs.svg)

*Figure 4. Programmable bootstrapping in the toy, with N = 64 and messages in Z₄.*

There is one catch, from $X^N = -1$. A phase $\varphi + N$ reads the coefficient $-v_\varphi$, so a table on the whole circle must be negacyclic. The usual remedy is a **padding bit**: the top bit of every message is kept at 0, so that the phase stays in the first half. The toy does this, with messages in $\mathbb{Z}_4$ stored as $m \cdot 2^{29}$, which uses 8 boxes of phase and leaves the upper 4 empty. Libraries hide this detail from the user.

The toy has an LWE key of 8 bits and $N = 64$. Its bootstrap follows the four steps:

```python id="tfhe-bootstrap"
def bootstrap(c, table):                           # returns a fresh encryption of table[m]
    a, b = c
    count[0] += 1
    sw = lambda x: round(x * 2 * N / Q) % (2 * N)  # switch the modulus from 2^32 to 2N
    box = N // p                                   # each message owns N/p coefficients
    v = [table[i // box] * D for i in range(N)]    # the lookup table as a polynomial
    acc = [0] * N, monomial(v, -sw(b + D // 2))    # X^(-b) * v, offset by half a box
    for ai, Gi in zip(a, BSK):                     # blind rotation: multiply by X^(a_i * s_i)
        rot = tuple(padd(monomial(P, sw(ai)), P, -1) for P in acc)
        acc = tuple(padd(x, y) for x, y in zip(acc, ext(Gi, rot)))
    A, B = acc                                     # sample extraction: the constant coefficient
    big_a = [A[0]] + [(-A[N - j]) & MASK for j in range(1, N)]
    na, nb = [0] * n, B[0]                         # key switching back to the small key s
    for j, ds in enumerate(zip(*decompose(big_a, BKS, LKS))):
        for d, (ka, kb) in zip(ds, KSK[j]):
            na = [(x - d * y) & MASK for x, y in zip(na, ka)]
            nb = (nb - d * kb) & MASK
    return na, nb
```

```text output-of="tfhe"
NAND: [1, 1, 1, 0]
table [3, 0, 2, 1]: [3, 0, 2, 1]
after 50 NANDs: bit 1, noise < 2^21, half a box = 2^28
40000 > 39999: 1, using 64 bootstraps
39999 > 40000: 0, using 64 bootstraps
```

The first line is the NAND truth table and the second applies an arbitrary table to each of the four messages. After 50 NANDs in a row the noise is still below $2^{21}$, far inside the half box of $2^{28}$ that a phase may drift before it lands on the wrong message: each bootstrap resets it. The last two lines compare 16-bit numbers. For each bit the circuit computes $d = x_i \oplus y_i$ and keeps $x_i$ where the bits differ and the result so far where they agree, $c \leftarrow (d \wedge x_i) \vee (\lnot d \wedge c)$. NOT costs nothing in TFHE, so that is 4 bootstraps per bit and 64 in all.

**Speed.** A Boolean bootstrap in TFHE-rs takes about 10 ms on one laptop core, which is $1/0.01 = 100$ logic gates per second per core. The comparison therefore needs about $64 \times 10 = 640$ ms on one core. Only the two bootstraps per bit that involve $c$ form a chain, so with enough cores the time falls towards $33 \times 10 = 330$ ms. In BFV a comparison has to be written as a polynomial of high degree, which uses up the depth budget quickly. TFHE's speed is per bit, though: arithmetic on 32-bit or 64-bit words multiplies the bootstrap count, and tables are small, a few bits of input, so wider functions are split into digits.

<details><summary>Full program: the TFHE toy</summary>

```python title="tfhe.py"
# Toy TFHE: LWE ciphertexts of small integers mod 2^32, a bootstrapping key of GGSW encryptions of
# the key bits, and programmable bootstrapping (blind rotation of a lookup table, sample extraction,
# key switching). Every logic gate is one bootstrap. For learning only: n = 8 and N = 64 give no
# security at all; real systems use a vetted library such as TFHE-rs or OpenFHE.
import random

rng = random.Random(2026)
Q, MASK = 2 ** 32, 2 ** 32 - 1
n, N, p = 8, 64, 4                       # small LWE key, ring degree, message space Z_4
D = Q // (2 * p)                         # message m is stored as m*D; the top bit stays 0 (padding)
BG, L, BKS, LKS = 2 ** 8, 2, 2 ** 4, 4   # digit bases and digit counts for the two keys


def noise(b):
    return rng.randint(-2 ** b, 2 ** b)


def pmul(a, b):                          # a*b in Z_Q[X]/(X^N + 1)
    r = [0] * N
    for i, x in enumerate(a):
        if x:
            for j, y in enumerate(b):
                if i + j < N:
                    r[i + j] += x * y
                else:
                    r[i + j - N] -= x * y
    return [c & MASK for c in r]


def padd(a, b, sign=1):
    return [(x + sign * y) & MASK for x, y in zip(a, b)]


def monomial(P, k):                      # X^k * P, with k taken mod 2N
    k, r = k % (2 * N), [0] * N
    for i, c in enumerate(P):
        j = i + k
        r[j % N] = (c if (j // N) % 2 == 0 else -c) & MASK
    return r


def decompose(vals, base, levels):       # signed digits d_j with v = sum d_j * Q / base^(j+1)
    logb = base.bit_length() - 1
    shift = 32 - levels * logb
    out = [[0] * len(vals) for _ in range(levels)]
    for i, c in enumerate(vals):
        v = (c + (1 << (shift - 1))) >> shift
        for j in reversed(range(levels)):
            d = v % base
            v //= base
            if d >= base // 2:
                d, v = d - base, v + 1
            out[j][i] = d
    return out


s = [rng.randint(0, 1) for _ in range(n)]          # small LWE key
S = [rng.randint(0, 1) for _ in range(N)]          # GLWE key (a polynomial)


def lwe(m, key=s):                                 # b = <a, key> + m*D + e
    a = [rng.randrange(Q) for _ in key]
    return a, (sum(x * y for x, y in zip(a, key)) + m * D + noise(10)) & MASK


def phase(c, key=s):
    a, b = c
    return (b - sum(x * y for x, y in zip(a, key))) & MASK


def decrypt(c):
    return round(phase(c) / D) % (2 * p)


def glwe(M):                                       # B = A*S + M + E
    A = [rng.randrange(Q) for _ in range(N)]
    return A, [(x + y + noise(8)) & MASK for x, y in zip(pmul(A, S), M)]


def ggsw(bit):                                     # rows that let ext() multiply by the bit
    rows = []
    for which in (0, 1):
        for j in range(L):
            A, B = glwe([0] * N)
            g = bit * Q // BG ** (j + 1)
            if which == 0:
                A = [(A[0] + g) & MASK] + A[1:]
            else:
                B = [(B[0] + g) & MASK] + B[1:]
            rows.append((A, B))
    return rows


def ext(G, C):                                     # external product: about bit * C
    rA, rB = [0] * N, [0] * N
    for d, (ga, gb) in zip(decompose(C[0], BG, L) + decompose(C[1], BG, L), G):
        rA, rB = padd(rA, pmul(d, ga)), padd(rB, pmul(d, gb))
    return rA, rB


BSK = [ggsw(bit) for bit in s]                     # bootstrapping key: the small key, encrypted
KSK = [[lwe(0) for _ in range(LKS)] for _ in range(N)]
for j in range(N):                                 # key switching key: S_j * Q / BKS^(l+1) under s
    for l in range(LKS):
        a, b = KSK[j][l]
        KSK[j][l] = a, (b + S[j] * Q // BKS ** (l + 1)) & MASK

count = [0]                                        # bootstraps done so far


def bootstrap(c, table):                           # returns a fresh encryption of table[m]
    a, b = c
    count[0] += 1
    sw = lambda x: round(x * 2 * N / Q) % (2 * N)  # switch the modulus from 2^32 to 2N
    box = N // p                                   # each message owns N/p coefficients
    v = [table[i // box] * D for i in range(N)]    # the lookup table as a polynomial
    acc = [0] * N, monomial(v, -sw(b + D // 2))    # X^(-b) * v, offset by half a box
    for ai, Gi in zip(a, BSK):                     # blind rotation: multiply by X^(a_i * s_i)
        rot = tuple(padd(monomial(P, sw(ai)), P, -1) for P in acc)
        acc = tuple(padd(x, y) for x, y in zip(acc, ext(Gi, rot)))
    A, B = acc                                     # sample extraction: the constant coefficient
    big_a = [A[0]] + [(-A[N - j]) & MASK for j in range(1, N)]
    na, nb = [0] * n, B[0]                         # key switching back to the small key s
    for j, ds in enumerate(zip(*decompose(big_a, BKS, LKS))):
        for d, (ka, kb) in zip(ds, KSK[j]):
            na = [(x - d * y) & MASK for x, y in zip(na, ka)]
            nb = (nb - d * kb) & MASK
    return na, nb


def gate(x, y, table):                             # x + y is 0, 1 or 2; the table decides
    return bootstrap(([(u + v) & MASK for u, v in zip(x[0], y[0])], (x[1] + y[1]) & MASK), table)


def NOT(x):                                        # 1 - x needs no bootstrap
    return [(-u) & MASK for u in x[0]], (D - x[1]) & MASK


NAND, AND, OR, XOR = [1, 1, 0, 0], [0, 0, 1, 0], [0, 1, 1, 0], [0, 1, 0, 0]
print("NAND:", [decrypt(gate(lwe(x), lwe(y), NAND)) for x in (0, 1) for y in (0, 1)])
print("table [3, 0, 2, 1]:", [decrypt(bootstrap(lwe(m), [3, 0, 2, 1])) for m in range(4)])
c, worst = lwe(1), 0
for i in range(50):                                # 50 NANDs in a row: c = NOT c each time
    c = gate(c, c, NAND)
    e = (phase(c) - decrypt(c) * D + Q // 2) % Q - Q // 2
    worst = max(worst, abs(e))
print(f"after 50 NANDs: bit {decrypt(c)}, noise < 2^{worst.bit_length()}, "
      f"half a box = 2^{(D // 2).bit_length() - 1}")


def greater(xs, ys):                               # x > y, bits least significant first
    c = lwe(0)
    for x, y in zip(xs, ys):                       # c = x_i if x_i != y_i, else c
        d = gate(x, y, XOR)
        c = gate(gate(d, x, AND), gate(NOT(d), c, AND), OR)
    return c


enc16 = lambda v: [lwe(v >> i & 1) for i in range(16)]
for x, y in ((40000, 39999), (39999, 40000)):
    count[0] = 0
    r = decrypt(greater(enc16(x), enc16(y)))
    print(f"{x} > {y}: {r}, using {count[0]} bootstraps")
```

</details>

**Tooling.** Zama's stack is built on TFHE: TFHE-rs is a Rust library, the Concrete compiler sits on top of it, and Concrete-ML compiles machine-learning models written in Python into sequences of programmable bootstraps. The programmer writes Python on encrypted integers, and the compiler chooses the parameters and the tables, which brings FHE programming close to ordinary programming.

<Quiz id="q6" />

<Quiz id="q7" />

## Bootstrapping in the four schemes {#bootstrapping}

Bootstrapping is the most expensive operation in every scheme; even TFHE spends almost all of its time inside it. What it must evaluate is the scheme's decryption. For BFV that is $\lfloor (t/q)(c_0 + c_1 s) \rceil \bmod t$ with the key replaced by its encryption, and it has two parts. The inner product $c_0 + c_1 s$ is linear in the encrypted key and fairly cheap. The rounding is nonlinear, and most research on bootstrapping is about evaluating it with a low-degree polynomial.

Gentry's squashing made decryption shallow at the price of an extra assumption, the hardness of a sparse subset sum. Modern schemes avoid it: they evaluate the linear part and then a polynomial that approximates the rounding. CKKS approximates the reduction $x \bmod q$ by a scaled sine. For $x = kq + m$ with $|m|$ much smaller than $q$,

$$
\frac{q}{2\pi}\,\sin\!\Bigl(\frac{2\pi x}{q}\Bigr) \approx m ,
$$

and with $m/q = 0.01$ the approximation is off by only 0.066%. Each generation of these techniques has brought a constant-factor gain. Gentry and Halevi's 2011 implementation needed about 30 minutes for one bootstrap. The first CKKS bootstrap, in 2018, took 139.8 s for a ciphertext of 128 slots at 12 bits of precision, about 1.1 s per slot, and later work in 2019 brought the amortized cost per slot down to milliseconds. Today a single-threaded bootstrap of a full CKKS ciphertext with $N = 2^{16}$ takes on the order of 10 s; multithreading and GPUs go well below that.

The schemes use two flavours.

- **Logic gate bootstrapping** (TFHE): one bit or small integer per ciphertext, about 10 ms per bootstrap on a laptop core, with a small lookup table applied for free.
- **Slot bootstrapping** (BGV, BFV, CKKS): all slots of a packed ciphertext refreshed at once, between about a second and a minute depending on the parameters, amortized over thousands of slots.

For $M$ independent operations on $p$-bit values, with $s$ slots per ciphertext and one bootstrap time $T_{\text{slot}}$ or $T_{\text{bit}}$,

$$
\begin{aligned}
\text{slots: } & O(M/s)\cdot T_{\text{slot}},\\
\text{bits: } & O(M p)\cdot T_{\text{bit}} .
\end{aligned}
$$

Many operations, few bits and linear algebra favour slots; few operations, wide values and bit-level logic favour TFHE. Take $T_{\text{slot}} = 10$ s with $s = 32768$ slots, and $T_{\text{bit}} = 10$ ms. A million independent 8-bit operations need 31 slot bootstraps, about 310 s, against $8 \times 10^6$ bit bootstraps, 80,000 s or about 22 hours. A single 16-bit comparison is the other way round: 0.64 s in TFHE against at least one 10-second slot bootstrap. Comparing raw bootstrap times (10 ms against 10 s) is therefore misleading; divide a slot bootstrap by the number of slots it refreshes, and remember that with $M = 1$ batching gives no benefit.

![A map in four layers: LWE (Regev, 2005); Ring-LWE (Lyubashevsky, Peikert, Regev, 2010); four schemes BGV 2012, BFV 2012, CKKS 2017 and TFHE 2016; uses: exact integers mod t in batches for BGV and BFV, approximate real numbers for CKKS, bits and tables with low latency for TFHE. A note says TFHE is usually stated on LWE and its ring variant GLWE over the torus.](figures/scheme-map.svg)

*Figure 5. Where the four schemes come from and what each is for.*

<Quiz id="q8" />

## A last exercise: choosing a scheme {#exercise}

A hospital stores one blood marker for each of 30,000 patients, encrypted, on a cloud server. It wants two things computed there: the average marker value over all patients, and for one patient's encrypted 16-bit reading, whether it exceeds a fixed threshold. Choose a scheme for each and estimate the cost.

> [!SOLUTION] Show solution
> 1. The average is a sum followed by a multiplication by the constant $1/30000$, and an approximate answer is fine. CKKS with $N = 2^{16}$ has $2^{15} = 32768$ slots, so all 30,000 values fit in one ciphertext.
> 2. Summing the slots takes $\log_2 32768 = 15$ rotate-and-add steps, and the constant multiplication uses one level. No bootstrap is needed.
> 3. The decrypted average is a CKKS output. Before it is published it should be flooded with noise, because raw CKKS decryptions can leak the key.
> 4. The threshold test is one comparison of 16-bit values. In TFHE it takes 64 bootstraps, about 0.64 s on one core. In CKKS it would need a high-degree approximation of a step function and probably a bootstrap of 10 s or more.
> 5. So the two tasks go to different schemes, CKKS for the average and TFHE for the comparison.

How large $N$ and $q$ must be for a given security level, which library implements what, and where FHE is deployed today are the subjects of the [next chapter](/fhe-parameters-libraries-and-limits).

## Sources {#sources}

- Brakerski, Gentry and Vaikuntanathan, (Leveled) Fully Homomorphic Encryption without Bootstrapping, ITCS 2012 (ePrint 2011/277).
- Brakerski, Fully Homomorphic Encryption without Modulus Switching from Classical GapSVP, CRYPTO 2012; Fan and Vercauteren, Somewhat Practical Fully Homomorphic Encryption, ePrint 2012/144.
- Lyubashevsky, Peikert and Regev, On Ideal Lattices and Learning with Errors over Rings, EUROCRYPT 2010; Regev, On Lattices, Learning with Errors, Random Linear Codes, and Cryptography, STOC 2005.
- Smart and Vercauteren, Fully Homomorphic SIMD Operations, Designs, Codes and Cryptography, 2014.
- Cheon, Kim, Kim and Song, Homomorphic Encryption for Arithmetic of Approximate Numbers, ASIACRYPT 2017; Cheon, Han, Kim, Kim and Song, Bootstrapping for Approximate Homomorphic Encryption, EUROCRYPT 2018.
- Li and Micciancio, On the Security of Homomorphic Encryption on Approximate Numbers, EUROCRYPT 2021; Cheon, Choe, Passelègue, Stehlé and Suvanto, Attacks Against the IND-CPA^D Security of Exact FHE Schemes, CCS 2024; Checri, Sirdey, Boudguiga and Bultel, On the Practical CPA^D Security of "exact" and Threshold FHE Schemes and Libraries, CRYPTO 2024.
- Ducas and Micciancio, FHEW, EUROCRYPT 2015; Chillotti, Gama, Georgieva and Izabachène, ASIACRYPT 2016 and Journal of Cryptology 2020; Chillotti, Joye and Paillier, Programmable Bootstrapping Enables Efficient Homomorphic Inference of Deep Neural Networks, CSCML 2021.
- Gentry and Halevi, Implementing Gentry's Fully-Homomorphic Encryption Scheme, EUROCRYPT 2011; Chen, Chillotti and Song, Improved Bootstrapping for Approximate Homomorphic Encryption, EUROCRYPT 2019.
- Guo, Nabokov, Suvanto and Johansson, Key Recovery Attacks on Approximate Homomorphic Encryption with Non-Worst-Case Noise Flooding Countermeasures, USENIX Security 2024.
- Microsoft SEAL, OpenFHE and Zama TFHE-rs documentation.
