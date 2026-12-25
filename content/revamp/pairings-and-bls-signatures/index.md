---
title: "Pairings and BLS Signatures"
slug: "pairings-and-bls-signatures"
date: "2026-12-24"
updated: "2026-12-24"
description: "What a bilinear pairing on an elliptic curve does and where it comes from, the pairing-friendly curves BN254 and BLS12-381, BLS signatures and how thousands of them collapse into one, the rogue-key attack and its defences, and how Ethereum's consensus layer uses all of it."
tags: [cryptography, pairings, bilinear-maps, weil-pairing, tate-pairing, bls12-381, bn254, bls-signatures, aggregate-signatures, rogue-key-attack, proof-of-possession, ethereum]
series: "cryptography"
series_order: 57
teaches: [crypto-bilinear-pairings, crypto-pairing-types, crypto-pairing-ddh-oracle, crypto-weil-and-tate-pairings, crypto-miller-algorithm, crypto-ate-and-optimal-pairings, crypto-pairing-friendly-curve-families, crypto-bn-curves, crypto-bls12-381, crypto-bls12-377-and-bw6-761, crypto-tnfs-and-pairing-security, crypto-bls-signatures, crypto-co-cdh, crypto-bls-security-proof, crypto-bls-key-and-subgroup-validation, crypto-bls-aggregation, crypto-rogue-key-attack, crypto-proof-of-possession, crypto-message-augmentation, crypto-bls-signature-modes, crypto-ethereum-consensus-bls, crypto-fast-aggregate-verify]
mentions: [crypto-embedding-degree, crypto-mov-and-frey-ruck, crypto-supersingular-curves, crypto-gap-diffie-hellman, crypto-hash-to-curve, crypto-identity-based-encryption, crypto-kzg-commitments, crypto-random-oracle-model, euf-cma, crypto-reduction-tightness, crypto-curve25519, crypto-p-256, schnorr-signatures, musig-multisignatures, shor-algorithm]
prerequisites: [elliptic-curves, ecdlp-and-scalar-multiplication, standard-curves-and-key-sizes, diffie-hellman-and-ecdh, digital-signatures-and-rsa-signatures, schnorr-dsa-and-ecdsa, reduction-proofs]
merged_from: []
---

Ethereum's proof-of-stake chain is run by hundreds of thousands of validators, and every one of them signs a vote in every 6.4-minute epoch. Checking each of those signatures on its own, on one processor core, would take longer than the epoch lasts. The chain gets away with it because its signatures can be added together: a few hundred votes on the same block become one 96-byte signature that is checked with two expensive operations instead of hundreds. The scheme is BLS, named after Boneh, Lynn and Shacham, and the operation that makes it work is a **pairing**, a map on elliptic curves that multiplies hidden exponents.

This chapter builds a pairing small enough to check by hand, shows where real pairings come from and which curves support them, and then derives BLS signatures, their aggregation, the attack that plain aggregation invites, and the way Ethereum's consensus layer puts the pieces together.

**Prerequisites:** [supersingular curves and the embedding degree](/elliptic-curves#supersingular), [the MOV attack](/ecdlp-and-scalar-multiplication#weak-curves), [the CDH and DDH problems](/diffie-hellman-and-ecdh#assumptions), [EUF-CMA security](/indistinguishability-and-unforgeability#euf-cma), [tightness of reductions](/reduction-proofs#tightness) and [Schnorr multi-signatures](/schnorr-dsa-and-ecdsa#musig).

## A map that multiplies exponents {#pairing-idea}

In a group where Diffie-Hellman is hard, anyone can add hidden exponents. From $[a]P$ and $[b]P$ we get $[a+b]P$ by one point addition, yet no one knows how to get $[ab]P$. A pairing adds the missing operation, once and in a different group: it takes two points and returns an element of a third group whose exponent is the product of the two point exponents.

> [!DEFINITION] Bilinear pairing
> Fix three cyclic groups $G_1$, $G_2$ and $G_T$, all of prime order $q$, with generators $g_1 \in G_1$ and $g_2 \in G_2$. We write $G_1$ and $G_2$ additively, like curve points, and $G_T$ multiplicatively. A **pairing** is a map $e : G_1 \times G_2 \to G_T$ that is
> 1. **bilinear**: $e([a]P, [b]Q) = e(P, Q)^{ab}$ for all $P \in G_1$, $Q \in G_2$ and integers $a, b$;
> 2. **non-degenerate**: $e(g_1, g_2) \ne 1$, so $e(g_1, g_2)$ generates $G_T$;
> 3. **efficient**: computable in polynomial time.

Bilinearity says that a scalar can move from one argument to the other, or out to the exponent: $e([a]P, Q) = e(P, [a]Q) = e(P, Q)^a$. Writing $P_1 = [x]g_1$, $P_2 = [y]g_1$ and $Q = [z]g_2$, bilinearity gives $e(P_1 + P_2, Q) = e(g_1, g_2)^{(x+y)z} = e(P_1, Q)\, e(P_2, Q)$, so the pairing turns point addition into multiplication in $G_T$.

That one extra multiplication of exponents is enough for a surprising amount of cryptography. Joux used it in 2000 for a key agreement among three parties in a single round. Boneh and Franklin built the first practical **identity-based encryption** from it in 2001, where a person's email address serves as the public key. The same year brought BLS signatures, the subject of most of this chapter. Kate, Zaverucha and Goldberg's polynomial commitments of 2010 (KZG) also rest on a pairing, and today they carry Ethereum's data-availability blobs (EIP-4844) and the PLONK family of proof systems. A single ordinary curve gives none of these, because its group has no such map.

![Three rounded boxes. On the left, the box G1 holds the point [a]g1; below it, the box G2 holds the point [b]g2. Arrows from both lead right into the box GT, which holds e(g1, g2) raised to the power ab. A label under the arrows says the exponents a and b meet and multiply. A small note under GT says the result can be compared with other elements of GT but cannot be turned back into a point.](figures/pairing-map.svg)

*Figure 1. A pairing takes one point from each source group and multiplies their hidden exponents in the target group.*

**Checking without computing.** A pairing does not solve the computational Diffie-Hellman problem. Given $A = [a]g_1$ and $B = [b]g_1$, finding $[ab]g_1$ is still as hard as before. What the pairing gives is a test: if someone hands us a candidate $C = [c]g_1$ together with $B^* = [b]g_2$, the copy of $B$ in the second group, then

$$
\begin{aligned}
e(C, g_2) &= e(g_1, g_2)^{c}, \\
e(A, B^*) &= e(g_1, g_2)^{ab},
\end{aligned}
$$

and the two agree exactly when $c \equiv ab \pmod q$. Deciding a Diffie-Hellman triple becomes easy while computing one stays hard, which is the [gap Diffie-Hellman](/diffie-hellman-and-ecdh#assumptions) situation. BLS verification is this same test, applied to a signature.

The program below runs the test in a toy pairing on the curve $y^2 = x^3 + x$ over $\mathbb{F}_{67}$, the supersingular curve of [the elliptic-curves chapter](/elliptic-curves#supersingular). Its 68 points contain a subgroup of order $q = 17$, generated by $G = (6, 17)$, and the pairing values lie in $\mathbb{F}_{67^2}$, written $a + bi$ with $i^2 = -1$. The toy programs in this chapter are for learning; real systems use a vetted library. With only 17 group elements every check can be made exhaustively.

```python title="bilinear.py"
# Check the toy pairing: bilinear, non-degenerate, and able to test a product of logs.
from toy_pairing import G, Q, add, fmul, fpow, mul, pair

gt = pair(G, G)
order = next(n for n in range(1, Q + 1) if fpow(gt, n) == (1, 0))
print("G =", G, "  e(G, G) =", gt, "  order", order)

ok = all(pair(mul(a, G), mul(b, G)) == fpow(gt, a * b)
         for a in range(Q) for b in range(Q))
print(f"e([a]G, [b]G) = e(G, G)^(ab) for all {Q * Q} pairs (a, b):", ok)

U, V, W = mul(2, G), mul(5, G), mul(11, G)
print("e(U + V, W) = e(U, W) e(V, W):", pair(add(U, V), W) == fmul(pair(U, W), pair(V, W)))

# Decide whether C = [ab]G from A = [a]G and B = [b]G, without knowing a or b.
A, B = mul(3, G), mul(5, G)
for c in (15, 14):
    print(f"C = [{c}]G:  e(C, G) == e(A, B)?", pair(mul(c, G), G) == pair(A, B))
```

```text output-of="bilinear"
G = (6, 17)   e(G, G) = (41, 53)   order 17
e([a]G, [b]G) = e(G, G)^(ab) for all 289 pairs (a, b): True
e(U + V, W) = e(U, W) e(V, W): True
C = [15]G:  e(C, G) == e(A, B)? True
C = [14]G:  e(C, G) == e(A, B)? False
```

The value $e(G, G) = 41 + 53i$ has order 17, so the pairing is non-degenerate, and all 289 pairs obey bilinearity. With $a = 3$ and $b = 5$ the test accepts $c = 15$ and rejects $c = 14$. In this toy one could of course find $a$ by trying all 17 values; at the real size of $q \approx 2^{255}$ the test is the only thing that remains easy.

<Quiz id="q1" />

## Symmetric and asymmetric pairings {#types}

The toy has $G_1 = G_2$: both arguments come from the same subgroup. Galbraith, Paterson and Smart sorted pairings into types by how the two source groups relate.

- **Type 1 (symmetric):** $G_1 = G_2$, as on supersingular curves; any element can be paired with any other.
- **Type 2:** $G_1 \ne G_2$, with an efficient map from $G_2$ to $G_1$ but none back. It is rarely used today.
- **Type 3 (asymmetric):** $G_1 \ne G_2$ and no efficient map between them in either direction is known.

Deployed systems use Type 3 on ordinary curves, because those curves reach a given security level with smaller fields and faster arithmetic. The price is a rule protocol designers must remember: from $[b]g_1$ nobody can compute $[b]g_2$, so whenever a check needs an exponent on the $G_2$ side, the protocol must publish that $G_2$ element itself. The value $B^*$ in the test above is an example, and so is the BLS public key below.

<Quiz id="q2" />

## Where pairings come from: Weil, Tate and Miller {#weil-tate}

Take a curve $E$ over $\mathbb{F}_p$ and a large prime $\ell$ dividing the number of points. The **$\ell$-torsion** $E[\ell]$ is the set of points $P$ with $[\ell]P = O$, counted over all extension fields of $\mathbb{F}_p$; it is a group isomorphic to $\mathbb{Z}_\ell \times \mathbb{Z}_\ell$. A pairing on $E$ sends two such points to an $\ell$-th root of unity. The roots of unity of order $\ell$ first appear in the field $\mathbb{F}_{p^k}$ for the smallest $k$ with

$$
\ell \mid p^k - 1 ,
$$

which is the **embedding degree** met in [the ECDLP chapter](/ecdlp-and-scalar-multiplication#weak-curves). So $G_T$ is the subgroup of order $\ell$ inside $\mathbb{F}_{p^k}^*$. For the toy, $\ell = 17$ divides $67^2 - 1 = 4488$ but not $67 - 1 = 66$, so $k = 2$.

**The Weil pairing.** For two points $P, Q \in E[\ell]$, choose rational functions $f_P$ and $f_Q$ on the curve whose zeros and poles sit at prescribed points: $f_P$ has a zero of order $\ell$ at $P$ and a pole of order $\ell$ at $O$, and $f_Q$ likewise for $Q$. The Weil pairing $e_W(P, Q)$ is a ratio of evaluations of these two functions, and it is an $\ell$-th root of unity. It is bilinear and **alternating**: $e_W(P, P) = 1$ for every $P$. Alternation, together with a similar degeneracy of the Tate pairing below on points defined over $\mathbb{F}_{67}$, is why the toy cannot pair a point with itself directly. It first applies a **distortion map**, $\psi(x, y) = (-x, iy)$, which sends a point of $E(\mathbb{F}_{67})$ to a point with coordinates in $\mathbb{F}_{67^2}$ that is independent of the original, and pairs $P$ with $\psi(Q)$.

**The Tate pairing.** The Tate pairing needs only one function. It evaluates $f_P$ at $Q$ and raises the result to a fixed power:

$$
e_T(P, Q) = f_P(Q)^{(p^k - 1)/\ell} .
$$

The **final exponentiation** lands the value in the subgroup of order $\ell$ and wipes out everything that depended on arbitrary choices. In the toy the exponent is $4488 / 17 = 264$, and since $264 = 4 \times 66$ is a multiple of $p - 1$, any factor that lies in $\mathbb{F}_{67}$ becomes 1. The toy uses this to skip the vertical lines of the computation, whose values at $\psi(Q)$ are such factors.

**Miller's algorithm.** The function $f_P$ has degree about $\ell$, far too large to write down, but Victor Miller showed in 1986 how to evaluate it at a point without ever writing it out. It walks through the bits of $\ell$ like double-and-add scalar multiplication. At every doubling of a running point $T$ it squares an accumulator and multiplies in the tangent line at $T$, evaluated at $Q$; at every 1 bit it multiplies in the line through $T$ and $P$. That takes $O(\log \ell)$ steps, each a few operations in $\mathbb{F}_{p^k}$. The function `pair` in the full program below is this loop for $\ell = 17$, followed by the power 264.

**Faster loops.** Because the Tate pairing needs one Miller function where the Weil pairing needs two, it is the cheaper of the two. The **ate** pairing of Hess, Smart and Vercauteren (2006) and its descendants, the R-ate pairing and Vercauteren's **optimal ate** pairing (2010), shorten the Miller loop further by running it over a small multiple related to the curve's Frobenius map. Every pairing deployed today is an optimal ate pairing on one of a handful of chosen curves.

**First used as an attack.** The pairing entered cryptography in 1993, when Menezes, Okamoto and Vanstone used the Weil pairing to move an elliptic-curve discrete logarithm into $\mathbb{F}_{p^k}^*$, and Frey and Rück did the same with the Tate pairing in 1994. Constructive cryptography turned the same property into a tool. The embedding degree has to be small for the pairing to be computable at all, and then the MOV reduction has to be harmless, which forces the field $\mathbb{F}_{p^k}$ to be large.

<details><summary>Full program: the toy pairing module</summary>

```python title="toy_pairing.py"
# A toy symmetric pairing on the curve y^2 = x^3 + x over F_67, written for learning.
# The group has 68 = 4 * 17 points; the pairing lives on the subgroup of order 17.
# Real systems use a vetted library and a pairing-friendly curve such as BLS12-381.
import hashlib

P, Q, H = 67, 17, 4          # field prime, prime subgroup order, cofactor
COUNT = [0]                  # how many pairings have been computed


def fmul(u, v):              # F_67^2 = F_67[i] / (i^2 + 1); (a, b) means a + b i
    return ((u[0] * v[0] - u[1] * v[1]) % P, (u[0] * v[1] + u[1] * v[0]) % P)


def fpow(u, e):
    r = (1, 0)
    while e:
        if e & 1:
            r = fmul(r, u)
        u, e = fmul(u, u), e >> 1
    return r


def slope(A, B):             # A + B is not O here
    if A == B:
        return (3 * A[0] * A[0] + 1) * pow(2 * A[1], -1, P) % P
    return (B[1] - A[1]) * pow(B[0] - A[0], -1, P) % P


def add(A, B):               # points are (x, y); None is the point at infinity O
    if A is None or B is None:
        return B if A is None else A
    if A[0] == B[0] and (A[1] + B[1]) % P == 0:
        return None
    lam = slope(A, B)
    x = (lam * lam - A[0] - B[0]) % P
    return (x, (lam * (A[0] - x) - A[1]) % P)


def neg(A):
    return None if A is None else (A[0], -A[1] % P)


def mul(k, A):               # [k]A by double-and-add
    R = None
    while k:
        if k & 1:
            R = add(R, A)
        A, k = add(A, A), k >> 1
    return R


def line(A, B, x, y):
    """The line through A and B, evaluated at the point (x, y i)."""
    if A[0] == B[0] and (A[1] + B[1]) % P == 0:
        return (1, 0)        # a vertical line has a value in F_67, which the final power removes
    lam = slope(A, B)
    return ((-A[1] - lam * (x - A[0])) % P, y)


def pair(A, B):
    """e(A, B): Miller's loop for f_17,A at psi(B) = (-x, y i), then the final power."""
    COUNT[0] += 1
    if A is None or B is None:
        return (1, 0)
    x, y = -B[0] % P, B[1]
    f, T = (1, 0), A
    for bit in bin(Q)[3:]:
        f, T = fmul(fmul(f, f), line(T, T, x, y)), add(T, T)
        if bit == "1":
            f, T = fmul(f, line(T, A, x, y)), add(T, A)
    return fpow(f, (P * P - 1) // Q)


def hash_to_point(msg, dst=b"SIG"):
    """Try-and-increment: hash to an x on the curve, then clear the cofactor."""
    for ctr in range(256):
        d = hashlib.sha256(dst + bytes([ctr]) + msg).digest()
        x = int.from_bytes(d, "big") % P
        rhs = (x ** 3 + x) % P
        if pow(rhs, (P - 1) // 2, P) == 1:               # rhs is a nonzero square
            R = mul(H, (x, pow(rhs, (P + 1) // 4, P)))   # square root, since 67 = 3 mod 4
            if R is not None:
                return R
    raise ValueError("no point found")


G = (6, 17)                  # a point of order 17: the generator of G1 = G2
```

</details>

> [!DEEPER] Going deeper: divisors and Miller functions
> A rational function on the curve has as many zeros as poles, counted with multiplicity, and the formal sum of its zeros minus its poles is its **divisor**. A divisor $\sum n_i (P_i)$ comes from some function exactly when $\sum n_i = 0$ and the points $P_i$ add up to $O$ on the curve. For $P \in E[\ell]$ the divisor $\ell(P) - \ell(O)$ passes both tests, so a function $f_P$ with that divisor exists. Miller's idea is to build it from the functions $f_j$ with divisor $j(P) - ([j]P) - (j-1)(O)$: the line through $[i]P$ and $[j]P$ divided by the vertical line at $[i+j]P$ gives $f_{i+j} = f_i f_j \cdot \text{line}/\text{vertical}$, and $f_\ell$ is the function wanted. The Weil pairing evaluates $f_P$ and $f_Q$ at divisors equivalent to $(Q) - (O)$ and $(P) - (O)$; it is bilinear, alternating and compatible with the Frobenius map, as Silverman's textbook and Galbraith's book prove. Costello's tutorial "Pairings for Beginners" works through small examples like the one in this chapter.

## Pairing-friendly curves {#pairing-friendly}

A random curve is useless for pairings. Balasubramanian and Koblitz showed in 1998 that its embedding degree is almost always about as large as $\ell$ itself. For P-256 that means $k \approx 2^{256}$, and one element of $\mathbb{F}_{p^k}$ would take about $256 \times 2^{256}$ bits to write down. Curve25519 is in the same position. These curves are safe from the MOV attack for exactly the reason that they cannot host a pairing.

A **pairing-friendly curve** has three properties: its number of points is $h \cdot \ell$ for a large prime $\ell$ and a small cofactor $h$; its embedding degree $k$ is small enough that arithmetic in $\mathbb{F}_{p^k}$ is practical; and $k$ is large enough that the discrete logarithm in $\mathbb{F}_{p^k}^*$ stays as hard as the one on the curve. Such curves are rare and must be built on purpose. Freeman, Scott and Teske's 2010 taxonomy collects the constructions, which cover embedding degrees from 1 up to about 50: supersingular curves with $k \le 6$ (usually 2 over a prime field), the MNT curves with $k = 3$, 4 or 6, the BN and BLS12 curves with $k = 12$, and KSS18, BLS24 and BLS48 above them. For current security levels the useful range is roughly 12 to 48.

![A horizontal scale of embedding degree k drawn in three zones. At the far left, supersingular curves sit at k = 2 in a zone marked too small: the field F_p^2 is only twice the curve's size and its discrete logarithm is easy. In the middle, BN254 and BLS12-381 sit at k = 12 in a zone marked pairing-friendly, with the field sizes 3,039 and 4,569 bits. At the far right, after a break in the axis, P-256 and Curve25519 sit at k about 2^256 in a zone marked too large: the field cannot even be written down.](figures/embedding-scale.svg)

*Figure 2. The embedding degree must be small enough to compute in, and large enough that the discrete logarithm in the target field stays hard.*

**BN curves.** Barreto and Naehrig published in 2005 a family with embedding degree 12 given by two polynomials in an integer seed $t$:

$$
\begin{aligned}
p(t) &= 36t^4 + 36t^3 + 24t^2 + 6t + 1, \\
n(t) &= 36t^4 + 36t^3 + 18t^2 + 6t + 1 .
\end{aligned}
$$

When both values are prime, there is a curve $y^2 = x^3 + b$ over $\mathbb{F}_{p}$ with exactly $n$ points, so the group has prime order and cofactor 1, as the title of their paper ("Pairing-Friendly Elliptic Curves of Prime Order") announces. "BN254" names any such curve with a 254-bit prime, and two are common. One has the seed $t = -(2^{62} + 2^{55} + 1)$. Ethereum's precompiled contracts of 2017 (EIP-196 and EIP-197, in the Byzantium upgrade) use the seed $t = 4965661367192848881$, under the name alt_bn128, so that contracts can verify zk-SNARKs on chain; the libsnark library uses the same curve for its Groth16 proofs. Both were designed for 128-bit security. The extended tower number field sieve of Kim and Barbulescu (2016) attacks the discrete logarithm in $\mathbb{F}_{p^{12}}^*$ faster, and Barbulescu and Duquesne's 2019 estimates put BN254 at about 100 bits. Any label calling BN254 a 128-bit curve is out of date.

**BLS curves and BLS12-381.** Barreto, Lynn and Scott published their own families in 2002, with common choices $k = 12$, 24 and 48. Sean Bowe designed **BLS12-381** for Zcash in 2017. It comes from the seed $x = -(2^{63} + 2^{62} + 2^{60} + 2^{57} + 2^{48} + 2^{16})$, whose few nonzero bits keep the Miller loop cheap, with group order $r = x^4 - x^2 + 1$ and field prime $p = (x-1)^2 r / 3 + x$. It has a 381-bit base field, a 255-bit group order and $k = 12$, so $G_T$ lives in a field of about $12 \times 381 = 4572$ bits (4569 bits exactly). After the number-field-sieve improvements its security is estimated at about 120 bits, with published estimates ranging from roughly 117 to 126. It carries Ethereum's consensus signatures, Zcash's Sapling proofs and Filecoin's proofs. A related pair, **BLS12-377** and **BW6-761**, is built so that the group order of BW6-761 equals the base-field prime of BLS12-377. A proof about BLS12-377 can then be verified inside a proof on BW6-761, one layer of recursion, which the Zexe system (first with the slower CP6-782 curve) and Aleo use.

The program below rebuilds both BN254 curves and BLS12-381 from their seeds, tests the primes and finds the embedding degree by brute force, and it compares the alt_bn128 field prime with the value published in EIP-196 and the BLS12-381 field prime with the value in the IRTF draft. All three curves have $k = 12$; the target fields have 3039 and 3044 bits for the two BN254 curves and 4569 bits for BLS12-381.

<details><summary>Full program: rebuilding BN254 and BLS12-381 from their seeds</summary>

```python title="curves.py"
# Rebuild BN254 and BLS12-381 from their seeds and find each embedding degree.
def is_prime(n):                      # Miller-Rabin with 12 fixed bases
    d, s = n - 1, 0
    while d % 2 == 0:
        d, s = d // 2, s + 1
    for a in (2, 3, 5, 7, 11, 13, 17, 19, 23, 29, 31, 37):
        x = pow(a, d, n)
        if x not in (1, n - 1) and all((x := x * x % n) != n - 1 for _ in range(s - 1)):
            return False
    return True

def bn(t):
    return (36*t**4 + 36*t**3 + 24*t**2 + 6*t + 1, 36*t**4 + 36*t**3 + 18*t**2 + 6*t + 1)

x = -(2**63 + 2**62 + 2**60 + 2**57 + 2**48 + 2**16)    # the BLS12-381 seed
r = x**4 - x**2 + 1
curves = {"BN254 (t = -(2^62 + 2^55 + 1))": bn(-(2**62 + 2**55 + 1)), "BN254 (alt_bn128)": bn(4965661367192848881),
          "BLS12-381": ((x - 1)**2 * r // 3 + x, r)}
for name, (p, n) in curves.items():
    k = next(k for k in range(1, 100) if pow(p, k, n) == 1)   # least k with n | p^k - 1
    print(f"{name}: p {p.bit_length()} bits, r {n.bit_length()} bits, both prime: "
          f"{is_prime(p) and is_prime(n)}, k = {k}, p^k has {(p**k).bit_length()} bits")
assert curves["BN254 (alt_bn128)"][0] == 21888242871839275222246405745257275088696311157297823662689037894645226208583
assert curves["BLS12-381"][0] == int("4002409555221667393417789825735904156556882819939007885332058136124031650490"
                                      "837864442687629129015664037894272559787")
print("alt_bn128 field prime and BLS12-381 field prime match their published values")
```

```text output-of="curves"
BN254 (t = -(2^62 + 2^55 + 1)): p 254 bits, r 254 bits, both prime: True, k = 12, p^k has 3039 bits
BN254 (alt_bn128): p 254 bits, r 254 bits, both prime: True, k = 12, p^k has 3044 bits
BLS12-381: p 381 bits, r 255 bits, both prime: True, k = 12, p^k has 4569 bits
alt_bn128 field prime and BLS12-381 field prime match their published values
```

</details>

**The field-size penalty.** Compare BLS12-381 with Curve25519. Curve25519 reaches about 128-bit security with a 255-bit field, because only the curve's discrete logarithm matters. BLS12-381 needs a 381-bit field for about 120 bits, because the discrete logarithm in $\mathbb{F}_{p^{12}}^*$ must be hard as well, and the number field sieve attacks that field more efficiently than any known method attacks the curve. Pairing-based systems therefore pay for their extra power with larger and slower arithmetic.

A warning about names: the BLS curves of Barreto, Lynn and Scott and the BLS signatures of Boneh, Lynn and Shacham are different things that share an abbreviation and one author, Ben Lynn. BLS12-381 is a BLS curve that is very often used for BLS signatures.

<Quiz id="q3" />

## BLS signatures {#bls}

Boneh, Lynn and Shacham presented their scheme at ASIACRYPT 2001 under the title "Short Signatures from the Weil Pairing". A signature is a single group element, and, as the [aggregation section](#aggregation) shows, signatures from many signers merge into a single one. Take a Type 3 pairing $e : G_1 \times G_2 \to G_T$ of prime order $q$ and a hash function $H$ that maps messages to points of $G_1$.

> [!DEFINITION] The BLS signature scheme
> - **KeyGen:** choose a random $sk \in \{1, \dots, q-1\}$ and publish $pk = [sk]g_2 \in G_2$.
> - **Sign:** $\sigma = [sk]H(m) \in G_1$.
> - **Verify:** accept when $e(\sigma, g_2) = e(H(m), pk)$.

Correctness is one line of bilinearity, moving the scalar from the first argument to the second:

$$
\begin{aligned}
e(\sigma, g_2) &= e([sk]H(m), g_2) \\
&= e(H(m), [sk]g_2) = e(H(m), pk).
\end{aligned}
$$

This is the product-of-logs test from the first section with $C = \sigma$, $A = H(m)$ and $B^* = pk$: the verifier checks that the discrete logarithm of $\sigma$ with respect to $H(m)$ equals the secret key, without learning either. The public key is the published $G_2$ copy that a Type 3 pairing needs.

**Hashing to the curve.** $H$ must produce a point whose discrete logarithm nobody knows; hashing to an integer $h$ and returning $[h]g_1$ would let anyone forge. The simplest method, used in the toy, is *try-and-increment*: hash the message with a counter to a candidate $x$, keep the first $x$ for which $x^3 + x$ is a square, take the square root as $y$, and multiply by the cofactor to land in the subgroup. Its running time depends on the message, which leaks through timing (see [constant-time programming](/constant-time-programming)). RFC 9380 (2023) standardises constant-time maps instead, including the simplified SWU map that Wahby and Boneh adapted to BLS12-381. A **domain separation tag** (the `dst` argument in the toy) makes hashes for different purposes independent.

**Sizes.** On BLS12-381 a compressed point of $G_1$ takes 48 bytes and one of $G_2$ 96 bytes, because $G_2$ lives over $\mathbb{F}_{p^2}$. With the definition above a signature is 48 bytes and a public key 96. The roles of the groups can be swapped: a deployment that stores many keys can put them in $G_1$ (48 bytes) and the signatures in $G_2$ (96 bytes). The IRTF draft calls the two variants minimal-signature-size and minimal-pubkey-size.

The program signs a message in the toy group with $sk = 7$. Unlike Schnorr and ECDSA, a BLS signature needs no per-signature nonce, so signing the same message twice gives the same signature, and the nonce-reuse disasters of ECDSA cannot happen.

```python title="bls_sign.py"
# Toy BLS signatures over the toy pairing (for learning; real systems use a vetted library).
from toy_pairing import G, add, mul, pair, hash_to_point

def sign(sk, m):                 # sigma = [sk] H(m): one curve point, no nonce
    return mul(sk, hash_to_point(m))

def verify(pk, m, sig):          # e(sigma, G) == e(H(m), pk)
    return pair(sig, G) == pair(hash_to_point(m), pk)

sk = 7                           # a real key is a random number below the group order
pk = mul(sk, G)
m = b"pay Bob 5 coins"
sig = sign(sk, m)
print("pk =", pk, "  H(m) =", hash_to_point(m), "  sig =", sig)
print("signing again gives the same sig:", sign(sk, m) == sig)
print("verify(pk, m, sig):", verify(pk, m, sig))
print("verify with another message:", verify(pk, b"pay Bob 500 coins", sig))
print("verify with sig + G:", verify(pk, m, add(sig, G)))

# A verifier that skips the identity check: the key O and the signature O pass for anything.
print("pk = O, sig = O on any message:", verify(None, b"Mallory owns the vault", None))
```

```text output-of="bls_sign"
pk = (36, 23)   H(m) = (9, 1)   sig = (21, 6)
signing again gives the same sig: True
verify(pk, m, sig): True
verify with another message: False
verify with sig + G: False
pk = O, sig = O on any message: True
```

The last line is a real danger. If a verifier accepts the point at infinity as a public key, then $e(O, g_2) = 1 = e(H(m), O)$ for every message, and the "signature" $O$ is valid on anything. Points outside the prime-order subgroup cause similar trouble: the curves that host $G_1$ and $G_2$ have cofactors, and a point with a small-order component falls outside the setting in which the scheme is analysed. The IRTF draft therefore requires a KeyValidate step that rejects the identity and checks subgroup membership for every public key, and a subgroup check on every signature before it is used. In the toy, with only 16 non-identity hash points, two messages often share a hash point; at real size that is as unlikely as a SHA-256 collision.

<Quiz id="q4" />

## Why BLS is secure {#security}

The security proof works in the random-oracle model, treating $H$ as a random function that the reduction controls, and it rests on a Diffie-Hellman problem that spans the two groups.

> [!DEFINITION] The co-CDH problem
> Given $g_1, [a]g_1 \in G_1$, $g_2, [a]g_2 \in G_2$ and a point $h \in G_1$, compute $[a]h$.

> [!THEOREM] Security of BLS
> If co-CDH is hard in $(G_1, G_2)$ and $H$ is modelled as a random oracle, then no efficient forger wins the EUF-CMA game against BLS.

The original paper stated the result for gap Diffie-Hellman groups, where DDH is easy and CDH is hard; the pairing is exactly the DDH oracle, and co-CDH is the form the assumption takes when the two groups differ.

> [!PROOF]
> Let $\mathcal{F}$ be a forger that makes at most $Q_H$ hash queries. The reduction receives a co-CDH instance and sets $pk = [a]g_2$, so it does not know the secret key. It guesses an index $j$ between 1 and $Q_H$. For the $i$-th new hash query $m_i$ with $i \ne j$, it picks a random $r_i$ and answers $H(m_i) = [r_i]g_1$; for the $j$-th it answers $h$. A signing query on $m_i \ne m_j$ is answered with $[r_i]\big([a]g_1\big) = [a]H(m_i)$, a valid signature computed without $a$. If $\mathcal{F}$ outputs a forgery on $m_j$, that forgery is $[a]h$, the co-CDH answer. The guess is right with probability $1/Q_H$, so a forger with success $\varepsilon$ gives a co-CDH solver with success about $\varepsilon / Q_H$.

The proof is loose by the factor $Q_H$, which is large because hashing costs an attacker almost nothing. As [the reduction-proofs chapter](/reduction-proofs#tightness) explains, a loose proof means the parameters must be larger than the bare co-CDH estimate suggests before the theorem promises the same security level.

<Quiz id="q5" />

## Aggregating signatures {#aggregation}

Boneh, Gentry, Lynn and Shacham noticed in 2003 that BLS signatures add up. Given $n$ signatures $\sigma_i = [sk_i]H(m_i)$ by $n$ signers on $n$ distinct messages, anyone can form

$$
\sigma_{\text{agg}} = \sigma_1 + \sigma_2 + \cdots + \sigma_n ,
$$

without any secret key, and a verifier who knows every $pk_i$ and $m_i$ accepts when

$$
e(\sigma_{\text{agg}}, g_2) = \prod_{i=1}^{n} e(H(m_i), pk_i) .
$$

Correctness is bilinearity applied once per term:

$$
\begin{aligned}
e\Big(\textstyle\sum_i [sk_i]H(m_i), g_2\Big)
&= \textstyle\prod_i e(H(m_i), g_2)^{sk_i} \\
&= \textstyle\prod_i e(H(m_i), pk_i) .
\end{aligned}
$$

![Three signers on the left, each holding a key sk1, sk2, sk3 and producing a signature sigma_i equal to sk_i times H(m_i). Arrows lead into an aggregator box in the middle that adds the three points into one signature sigma_agg of 48 bytes. An arrow leads right to a verifier box that checks e(sigma_agg, g2) against the product of e(H(m_i), pk_i), using n + 1 = 4 pairings. A note under the aggregator says it holds no secret.](figures/aggregation.svg)

*Figure 3. BLS aggregation: the aggregator holds no secret, and the output stays one point however many signers there are.*

The aggregate is one point of $G_1$, 48 bytes on BLS12-381, whether it combines three signatures or three thousand. Verification does not get cheaper in the same way: $n$ distinct messages still need $n + 1$ pairings. Implementations compute them as one **multi-pairing**, running the $n + 1$ Miller loops side by side and sharing a single final exponentiation, which saves a large constant factor.

When all signers sign the same message the right-hand side collapses. Bilinearity in the second argument gives $\prod_i e(H(m), pk_i) = e\big(H(m), \sum_i pk_i\big)$, so the verifier adds the public keys and needs only two pairings, however many signers there are. The program aggregates three toy signatures both ways and counts the pairings.

```python title="aggregate.py"
# Aggregate three toy BLS signatures, then verify a same-message aggregate with two pairings.
from toy_pairing import COUNT, G, add, fmul, mul, pair, hash_to_point

sks = [3, 7, 12]
pks = [mul(sk, G) for sk in sks]
msgs = [b"block 1 is valid", b"block 2 is valid", b"block 3 is valid"]
agg = None
for sk, m in zip(sks, msgs):     # anyone can add signatures: no secret is needed
    agg = add(agg, mul(sk, hash_to_point(m)))

COUNT[0] = 0
rhs = (1, 0)
for pk, m in zip(pks, msgs):
    rhs = fmul(rhs, pair(hash_to_point(m), pk))
print("aggregate", agg, "verifies:", pair(agg, G) == rhs, "  pairings:", COUNT[0])

vote = b"head is block 3"        # every signer signs the same message
agg2, apk = None, None
for sk, pk in zip(sks, pks):
    agg2, apk = add(agg2, mul(sk, hash_to_point(vote))), add(apk, pk)
COUNT[0] = 0
ok = pair(agg2, G) == pair(hash_to_point(vote), apk)
print("same-message aggregate", agg2, "with summed key", apk, "verifies:", ok, "  pairings:", COUNT[0])
```

```text output-of="aggregate"
aggregate (62, 2) verifies: True   pairings: 4
same-message aggregate (36, 23) with summed key (62, 65) verifies: True   pairings: 2
```

Three distinct messages took $3 + 1 = 4$ pairings, and the same-message aggregate took 2. That shortcut is what makes Ethereum's votes affordable, and it is also exactly what an attacker exploits next.

## The rogue-key attack {#rogue-key}

Suppose a system accepts any public key a user registers and verifies same-message aggregates by adding keys. Alice has registered $pk_A$. Mallory picks a number $t$ and registers

$$
pk_M = [t]g_2 - pk_A .
$$

She cannot know the discrete logarithm of $pk_M$, because that would require Alice's secret key. She does not need it. The two keys add up to $pk_A + pk_M = [t]g_2$, a key whose secret Mallory does know, so she outputs $\sigma = [t]H(m)$ and claims that Alice and she both signed $m$. The verifier's check passes:

$$
\begin{aligned}
e(\sigma, g_2) &= e(H(m), g_2)^{t} \\
&= e(H(m), pk_A + pk_M) .
\end{aligned}
$$

Alice never signed anything. The same trick works against any scheme that combines keys linearly, which is why [Schnorr multi-signatures](/schnorr-dsa-and-ecdsa#musig) needed MuSig's key coefficients.

**A worked example by hand.** To keep the numbers small, let $G_2$ be the subgroup of order 11 in the integers modulo 23 under multiplication, generated by $g = 4$. In this multiplicative notation adding points becomes multiplying numbers, and $[t]g$ becomes $g^t$. Alice's secret key is 6. Mallory picks $t = 9$. Compute Mallory's key and check that the combined key is $g^9$.

> [!SOLUTION] Show solution
> 1. Alice's public key is $pk_A = 4^6 \bmod 23$. Since $4^2 = 16$ and $4^3 = 64 \equiv 18$, we get $4^6 = 18^2 = 324 \equiv 2$, so $pk_A = 2$.
> 2. Mallory needs $g^t = 4^9 = 4^6 \cdot 4^3 \equiv 2 \cdot 18 = 36 \equiv 13$.
> 3. The inverse of $pk_A$ is $2^{-1} \equiv 12$, because $2 \cdot 12 = 24 \equiv 1 \pmod{23}$.
> 4. Mallory's key is
>    $$pk_M = g^t \cdot pk_A^{-1} = 13 \cdot 12 = 156 \equiv 18 \pmod{23}.$$
> 5. The combined key is
>    $$pk_A \cdot pk_M = 2 \cdot 18 = 36 \equiv 13 = 4^9 ,$$
>    whose logarithm 9 Mallory knows. Her own key $18 = 4^3$ has logarithm $9 - 6 = 3$, which she could only compute from Alice's secret; in this tiny group she could find it by trial, but in a group of order $2^{255}$ she cannot.

The program runs the same attack on the toy curve with the same numbers, $sk_A = 6$ and $t = 9$, and then tries the two standard defences.

```python title="rogue_key.py"
# The rogue-key attack on plain aggregation, and the two defences (toy group, for learning).
from toy_pairing import G, add, fmul, mul, neg, pair, hash_to_point

def agg_verify(pks, msgs, sig, aug=False):
    rhs = (1, 0)
    for pk, m in zip(pks, msgs):
        rhs = fmul(rhs, pair(hash_to_point(str(pk).encode() + m if aug else m), pk))
    return pair(sig, G) == rhs

pk_A = mul(6, G)                 # Alice's honest key; Mallory never learns the 6
t = 9                            # Mallory's choice
pk_M = add(mul(t, G), neg(pk_A)) # pk_M = [t]G - pk_A
m = b"Alice and Mallory both approve this transfer"
forged = mul(t, hash_to_point(m))
print("pk_A =", pk_A, " pk_M =", pk_M, " pk_A + pk_M =", add(pk_A, pk_M), "= [9]G:", add(pk_A, pk_M) == mul(t, G))
print("plain aggregation accepts the forgery:", agg_verify([pk_A, pk_M], [m, m], forged))
print("message augmentation accepts it:", agg_verify([pk_A, pk_M], [m, m], forged, aug=True))

# Proof of possession: a signature on the key itself, under a separate hash tag.
def pop_ok(pk, proof):
    return pair(proof, G) == pair(hash_to_point(str(pk).encode(), b"POP"), pk)
print("Alice's proof is valid:", pop_ok(pk_A, mul(6, hash_to_point(str(pk_A).encode(), b"POP"))))
print("Mallory's proof made with t is valid:", pop_ok(pk_M, mul(t, hash_to_point(str(pk_M).encode(), b"POP"))))
```

```text output-of="rogue_key"
pk_A = (64, 29)  pk_M = (21, 6)  pk_A + pk_M = (17, 46) = [9]G: True
plain aggregation accepts the forgery: True
message augmentation accepts it: False
Alice's proof is valid: True
Mallory's proof made with t is valid: False
```

**Three answers from the literature.** The aggregate scheme of Boneh, Gentry, Lynn and Shacham avoided the problem by insisting that all messages in an aggregate be distinct, which rules out the forgery above because it uses one message twice. Boldyreva (PKC 2003) proved multi-signature security in the **knowledge-of-secret-key** model, which assumes that every registered key comes with its owner's knowledge of the secret, and Ristenpart and Yilek (EUROCRYPT 2007) showed how to enforce that assumption in practice with a **proof of possession**. Two defences allow several signers to sign the same message, and both are used today.

- **Proof of possession (PoP).** Each key is registered together with a BLS signature on the key itself, $[sk]H_{\text{pop}}(pk)$, under a separate hash tag. Making that signature requires the discrete logarithm of the key, which is what Mallory lacks for $pk_M$. In the program, her best attempt using $t$ fails, while Alice's proof passes.
- **Message augmentation.** Each signer signs $H(pk \,\|\, m)$ instead of $H(m)$. Two signers then never sign the same hashed message, the key sum shortcut disappears, and the forgery fails, as the third line of the output shows. The cost is that every aggregate needs $n + 1$ pairings.

<Quiz id="q6" />

## Three ways to run BLS {#modes}

The IRTF's Crypto Forum Research Group has written these choices down in the Internet-Draft "BLS Signatures" (draft-irtf-cfrg-bls-signature, version 07 of July 2026, intended for Informational status and not yet an RFC). It defines three schemes that share the key generation and the basic signing equation and differ in how they stop rogue keys.

| Scheme | How it stops rogue keys | Same-message aggregate |
|---|---|---|
| Basic | the verifier rejects an aggregate whose messages are not all distinct | not allowed |
| Message augmentation | each signer signs $pk \,\|\, m$, so hashed messages always differ | allowed, with $n + 1$ pairings |
| Proof of possession | every key is accepted only with a valid PoP | allowed, with 2 pairings (FastAggregateVerify) |

Each scheme comes with its own ciphersuite identifiers and hash tags, so a signature made under one is not valid under another. A protocol must state which scheme it uses, and an implementation must not mix them.

<Quiz id="q7" />

## BLS in Ethereum's consensus layer {#ethereum}

What was called Ethereum 2.0 is now the **consensus layer** of Ethereum, run by the beacon chain, and it is by far the largest BLS deployment. Its validators each stake ETH: originally exactly 32 ETH per validator, and since the Pectra upgrade of 7 May 2025 (EIP-7251) up to 2048 ETH of effective balance on one validator. Large operators have since consolidated many validators into fewer. The number of active validators peaked near 1.1 million in mid-2025 and was roughly 680,000 to 700,000 by late December 2026, with about 44 million ETH staked; explorers count slightly differently, so treat these as round figures.

**Time.** The chain advances in slots of 12 seconds, and 32 slots form an epoch:

$$
32 \times 12\ \text{s} = 384\ \text{s} = 6.4\ \text{minutes}.
$$

Every active validator makes one **attestation**, a signed vote on the current head and checkpoints, once per epoch. Validators also sign block proposals when chosen, and a **sync committee** of 512 validators signs every slot so that light clients can follow the chain cheaply.

![A timeline of one epoch drawn as a row of 32 slots of 12 seconds each, labelled 384 seconds or 6.4 minutes in total. Under one slot, a committee of validators sends attestations to a few aggregators, which pass one aggregate signature and a participation bitfield to the block. Below the timeline, two bars compare the pairings per epoch for 800,000 attestations: 1,600,000 when every signature is checked alone, against 4,096 with one aggregate for each of the 2,048 committees.](figures/epoch.svg)

*Figure 4. One epoch of the beacon chain, and the pairing count with and without aggregation (illustrative numbers from the worked example below).*

**Curve conventions.** Ethereum uses BLS12-381 in proof-of-possession mode with the groups swapped relative to the definition above: public keys are 48-byte points of $G_1$, which keeps the validator registry compact, signatures are 96-byte points of $G_2$, and messages are hashed to $G_2$. The verification equation swaps its arguments to match.

**Aggregation.** Validators are split into committees, and the members of a committee attest to the same vote. In each committee about 16 members are selected as **aggregators** by a selection proof, a BLS signature on the slot number whose hash decides whether they are chosen, which works like a verifiable random function. Each aggregator adds the attestations it has collected and publishes the aggregate with a **bitfield** marking which committee members took part. A node checks the aggregate with FastAggregateVerify:

$$
e(g_1, \sigma_{\text{agg}}) = e\Big(\textstyle\sum_{i \in S} pk_i,\ H(\text{vote})\Big),
$$

where $S$ is the set of members the bitfield marks, with their keys read from the registry. For $|S|$ signers that is $|S| - 1$ point additions and a two-pairing product in place of $|S| + 1$ pairings.

**A cost estimate.** Suppose 800,000 validators, a round number between the 2025 peak and today's count, and suppose one pairing takes about 1 ms. Checking every attestation alone costs two pairings each:

$$
\begin{aligned}
800{,}000 \times 2 &= 1{,}600{,}000 \text{ pairings} \\
&\approx 1600\ \text{s} \approx 26.7 \text{ minutes},
\end{aligned}
$$

more than four epochs of work for every 6.4-minute epoch. The consensus specification aims for committees of at least 128 validators but allows at most 64 committees per slot, so 800,000 validators fill all $64 \times 32 = 2048$ committees of the epoch, about 391 validators each. With one aggregate per committee, verifying them takes $2 \times 2048 = 4096$ pairings, about 4.1 seconds, plus $800{,}000 - 2048 = 797{,}952$ point additions, each of which costs a tiny fraction of a pairing.

**Deposits and the proof of possession.** A deposit that creates a new validator includes a proof of possession for its BLS key, and the execution-layer deposit contract leaves that proof unchecked. Since Pectra the execution layer has BLS12-381 precompiles (EIP-2537), but the contract still does not verify deposits. The consensus layer checks the proof when it processes the deposit (queued on chain under EIP-6110), and only when the deposit would create a new validator; a top-up to an existing key carries no check. A deposit with an invalid proof is skipped, and the ETH it carried is effectively lost.

The rogue-key defence holds only if every piece is in place. A client that accepted keys without checking their proofs, or that trusted an aggregate's bitfield without taking the keys from its own registry, would reopen the attack of the previous section. Like every scheme built on discrete logarithms, BLS would also fall to [Shor's algorithm](/what-shor-breaks) on a large quantum computer.

<Quiz id="q8" />

## A last exercise: checking a sync committee {#exercise}

A light client follows the chain through the sync committee. In one slot, 400 of the 512 members signed the block root, and the client receives their aggregate signature with a bitfield of 512 bits. How many point additions and pairings does FastAggregateVerify need, and how many pairings would checking the 400 signatures one by one need? What must the client do with the bitfield before trusting the result?

> [!SOLUTION] Show solution
> 1. The bitfield marks 400 members, so the client adds their 400 public keys: $400 - 1 = 399$ point additions.
> 2. It then checks $e(g_1, \sigma_{\text{agg}}) = e(pk_{\text{sum}}, H(\text{root}))$, a product of 2 pairings.
> 3. One by one, each signature needs 2 pairings, so $400 \times 2 = 800$ pairings.
> 4. The client must look up the 400 keys in the committee it already trusts, the one announced in an earlier, verified block. If it took the keys from the message itself, an attacker could supply a rogue key and forge the aggregate.

The [next chapter](/threshold-and-multi-signatures) turns from adding signatures to splitting a signing key, with threshold signatures and the Schnorr multi-signatures MuSig2 and FROST.
