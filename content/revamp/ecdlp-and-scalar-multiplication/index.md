---
title: "The Elliptic Curve Discrete Logarithm and Scalar Multiplication"
slug: "ecdlp-and-scalar-multiplication"
date: "2026-12-24"
updated: "2026-12-24"
description: "Why recovering k from [k]G is hard on a well-chosen elliptic curve, which curves make it easy, and how to compute [k]G quickly and without leaking k: double-and-add, the Montgomery ladder, NAF, windows and the GLV endomorphism."
tags: [cryptography, elliptic-curves, ecdlp, pollard-rho, pohlig-hellman, mov-attack, montgomery-ladder, x25519, naf, glv, side-channels]
series: "cryptography"
series_order: 35
teaches: [crypto-ecdlp, crypto-ec-cdh-and-ec-ddh, crypto-index-calculus-fails-on-curves, crypto-ecdlp-vs-nfs-key-sizes, crypto-pollard-rho-on-curves, crypto-distinguished-points-parallel-rho, crypto-pohlig-hellman-on-curves, crypto-mov-and-frey-ruck, crypto-embedding-degree, crypto-anomalous-curves-smart-attack, crypto-curve-selection-criteria, crypto-ecdlp-records, crypto-double-and-add, crypto-spa-on-scalar-multiplication, crypto-montgomery-ladder, crypto-x-only-ladder, crypto-constant-time-cswap, crypto-dpa-and-blinding, crypto-fixed-window-scalar-multiplication, crypto-naf-and-wnaf, crypto-shamir-trick, crypto-glv-endomorphism, crypto-fixed-base-combs]
mentions: [crypto-baby-step-giant-step, crypto-pollard-rho-dlog, crypto-pohlig-hellman, crypto-square-and-multiply, ddh-assumption, number-field-sieve, weil-pairing, tate-pairing, x25519, ecdh, ecdsa, p-256, curve25519, secp256k1, gls-method, shor-algorithm, hws-spa, hws-montgomery-ladder]
prerequisites: [groups-for-cryptography, modular-arithmetic, elgamal-and-hybrid-encryption, elliptic-curves]
merged_from: []
---

Every elliptic-curve key pair is a scalar $k$ and the point $[k]G$, the base point $G$ added to itself $k$ times. Two questions decide whether this is a good foundation for cryptography. Going backwards from $[k]G$ to $k$ must be infeasible, and going forwards must be fast and must not leak $k$ to anyone who watches the computation. When Neal Koblitz proposed elliptic-curve cryptography in 1987, he expected the backward problem to be harder on curves than the discrete logarithm modulo a prime. Nearly forty years of attacks have borne that out.

The first half of this chapter is about the backward direction: the problem, the generic attacks that set key sizes, and the special curves on which the problem collapses. The second half computes $[k]G$, first in the obvious way, then in ways that resist power analysis and run faster.

**Prerequisites:** [point addition on a curve over a prime field](/elliptic-curves), the [discrete logarithm problem](/groups-for-cryptography#dlp) with [baby-step giant-step](/groups-for-cryptography#bsgs), [Pollard's rho](/groups-for-cryptography#rho) and [Pohlig-Hellman](/groups-for-cryptography#pohlig-hellman), [square-and-multiply](/modular-arithmetic#modexp), and the [DLP, CDH and DDH assumptions](/elgamal-and-hybrid-encryption#assumptions).

## The elliptic curve discrete logarithm problem {#ecdlp}

RSA is only as strong as factoring is hard. Elliptic-curve cryptography rests in the same way on one problem.

> [!DEFINITION] ECDLP
> Let $E$ be an elliptic curve over $\mathbb{F}_p$ and $G$ a point of prime order $q$. Given $E$, $G$, $q$ and a point $Q$ in the subgroup $\langle G \rangle$, find the integer $k \in \{0, 1, \dots, q-1\}$ with $Q = [k]G$.

The problem is the discrete logarithm of the [groups chapter](/groups-for-cryptography#dlp), written additively: exponentiation $g^k$ becomes the scalar multiple $[k]G$. On a tiny curve it is easy. The curve $y^2 = x^3 + x + 1$ over $\mathbb{F}_{23}$ has 28 points, and $G = (0, 1)$ generates all of them. Given $Q = (7, 11)$, an attacker lists $G, [2]G, [3]G, \dots$ until $Q$ appears. Like every program in this series, the one below is for learning; real systems use a vetted library.

```python title="ecdlp_small.py"
# The ECDLP on a curve small enough to solve by listing multiples of G.
from ec import Curve

E = Curve(23, 1, 1)                     # y^2 = x^3 + x + 1 over F_23
G, Q = (0, 1), (7, 11)
n = E.count()
print("points on the curve, O included:", n)

R, k = G, 1
while R != Q:                           # exhaustive search: G, 2G, 3G, ...
    print(f"[{k}]G = {R}")
    R, k = E.add(R, G), k + 1
print(f"[{k}]G = {R} = Q, so k = {k}")

# Pohlig-Hellman: n = 28 = 4 * 7, so solve modulo 4 and modulo 7
for m in (4, 7):
    Gm, Qm = E.mul(n // m, G), E.mul(n // m, Q)   # in the subgroup of order m
    d = next(d for d in range(m) if E.mul(d, Gm) == Qm)
    print(f"k mod {m} = {d}, from {m} candidates")
print("the only k below 28 with both remainders:",
      [x for x in range(n) if x % 4 == 2 and x % 7 == 6])
```

```text output-of="ecdlp_small"
points on the curve, O included: 28
[1]G = (0, 1)
[2]G = (6, 19)
[3]G = (3, 13)
[4]G = (13, 16)
[5]G = (18, 3)
[6]G = (7, 11) = Q, so k = 6
k mod 4 = 2, from 4 candidates
k mod 7 = 6, from 7 candidates
the only k below 28 with both remainders: [6]
```

<details><summary>Full program: the small-curve module</summary>

```python title="ec.py"
# Affine arithmetic on y^2 = x^3 + ax + b over F_p. The point at infinity O
# is None. A toy for learning; real systems use a vetted library.
class Curve:
    def __init__(self, p, a, b):
        self.p, self.a, self.b = p, a % p, b % p

    def on_curve(self, P):
        if P is None:
            return True
        x, y = P
        return (y * y - x ** 3 - self.a * x - self.b) % self.p == 0

    def neg(self, P):
        return None if P is None else (P[0], -P[1] % self.p)

    def add(self, P, Q):
        if P is None or Q is None:
            return Q if P is None else P
        p, (x1, y1), (x2, y2) = self.p, P, Q
        if x1 == x2 and (y1 + y2) % p == 0:
            return None                      # P + (-P) = O
        if P == Q:
            lam = (3 * x1 * x1 + self.a) * pow(2 * y1, -1, p) % p
        else:
            lam = (y2 - y1) * pow(x2 - x1, -1, p) % p
        x3 = (lam * lam - x1 - x2) % p
        return x3, (lam * (x1 - x3) - y1) % p

    def mul(self, k, P):                     # double-and-add, left to right
        R = None
        for bit in bin(k)[2:]:
            R = self.add(R, R)
            if bit == "1":
                R = self.add(R, P)
        return R

    def count(self):                         # brute force: tiny p only
        p, squares = self.p, {}
        for y in range(p):
            squares[y * y % p] = squares.get(y * y % p, 0) + 1
        return 1 + sum(squares.get((x ** 3 + self.a * x + self.b) % p, 0)
                       for x in range(p))
```

</details>

The search took five additions. For a subgroup of order $q \approx 2^{256}$ it would take on the order of $2^{256}$, and the rest of the first half asks whether anything does much better. The second part of the program is a preview of [Pohlig-Hellman](#pohlig-hellman); this example group has order 28, which is not prime, and that makes it weaker than its size suggests.

Two weaker problems sit on top of the ECDLP, exactly as CDH and DDH sit on top of the discrete logarithm in [ElGamal](/elgamal-and-hybrid-encryption#assumptions).

> [!DEFINITION] EC-CDH and EC-DDH
> - **EC-CDH:** given $[a]G$ and $[b]G$ for random $a, b$, compute $[ab]G$.
> - **EC-DDH:** given $[a]G$, $[b]G$ and a point $R$, decide whether $R = [ab]G$ or $R$ is a random point of $\langle G \rangle$.

The implications run one way. Anyone who can solve the ECDLP recovers $a$ from $[a]G$ and computes $[ab]G = [a]\,([b]G)$, so an ECDLP solver gives an EC-CDH solver. Anyone who can compute $[ab]G$ compares it with $R$, so an EC-CDH solver gives an EC-DDH distinguisher. Hardness therefore flows the other way: if EC-DDH is hard, so are EC-CDH and the ECDLP.

In the prime-order subgroups of the standard curves, EC-DDH is believed to be hard, and that is the assumption behind the security proof of elliptic-curve ElGamal. The full group $\mathbb{Z}_p^*$ fails here, because the Legendre symbol reveals whether an exponent is even, as the [ElGamal chapter](/elgamal-and-hybrid-encryption#ddh-fails) showed. A curve subgroup of prime order $q$ has no index-2 subgroup to leak such a bit.

<Quiz id="q1" />

## Why curves resist index calculus {#index-calculus}

Three attacks work in any cyclic group because they use only the group operation and equality tests: [baby-step giant-step](/groups-for-cryptography#bsgs), [Pollard's rho](/groups-for-cryptography#rho) and [Pohlig-Hellman](/groups-for-cryptography#pohlig-hellman). In $\mathbb{Z}_p^*$ an attacker has a fourth, stronger weapon, **index calculus**. It picks a factor base of small primes, finds many powers $g^r \bmod p$ that happen to factor completely over that base, and turns each one into a linear equation in the unknown logarithms of the small primes. After enough equations, linear algebra gives every logarithm in the base, and the logarithm of any target follows.

Index calculus needs the elements to factor into small pieces. Integers do. A point on a curve has no analogue of being a product of small points, so there is no factor base, no relations and no linear system. Decades of attempts to invent one for curves over prime fields have failed.

The consequence is a difference in kind between the two growth rates. For a modulus $p$, the number field sieve computes discrete logarithms in $\mathbb{Z}_p^*$ in time

$$
\exp\!\Big(O\big((\log p)^{1/3} (\log \log p)^{2/3}\big)\Big),
$$

which is **subexponential**: it grows more slowly than any fixed power of $p$. The best ECDLP attacks are the generic ones, which cost about $\sqrt{q}$ operations, and that is **fully exponential** in the bit length. A 3072-bit prime field and a 256-bit curve group both give about $2^{128}$ operations of work, so the curve key is 12 times shorter.

![A chart with key or group size in bits on a linear horizontal axis from 0 to 16384 and attack cost in bits of security on the vertical axis from 0 to 256. A steep straight line for elliptic-curve groups rises from the origin with cost equal to half the size, through 256 bits at 128 and 512 bits at 256. A curve for RSA and finite-field Diffie-Hellman rises ever more slowly through the points 1024 bits for 80, 2048 for 112, 3072 for 128, 7680 for 192 and 15360 for 256. Dashed horizontal lines at 128 and 256 bits join the elliptic-curve line to the RSA curve and are labelled 12 times and 30 times.](figures/attack-cost.svg)

*Figure 1. Key size against the cost of the best known attack. The elliptic-curve line keeps its slope, while the RSA curve flattens.*

| Security level | Curve group | RSA or finite-field DH | Ratio |
|---|---|---|---|
| 128 bits | 256 bits | 3072 bits | 12 |
| 256 bits | 512 bits | 15360 bits | 30 |

The gap widens with the level, because the RSA curve keeps flattening while the elliptic-curve line keeps its slope of one half.

No theorem says that a subexponential ECDLP algorithm cannot exist. The evidence is empirical: many strong researchers have tried and failed. They have, however, found special families of curves on which the problem is easy, and the [section on weak curves](#weak-curves) lists them.

<Quiz id="q2" />

## Pollard's rho on a curve {#rho}

Rho is the attack that actually sets elliptic-curve key sizes, because it matches baby-step giant-step in time and needs almost no memory. The [groups chapter](/groups-for-cryptography#rho) ran it in $\mathbb{Z}_p^*$; on a curve the bookkeeping is the same in additive notation.

Choose a step function $f$ that maps a point to another point and is cheap to compute, and walk $P_{i+1} = f(P_i)$. Choose $f$ so that every point on the walk is a known combination

$$
P_i = [a_i]G + [b_i]Q,
$$

for example by adding one of a few fixed points $[c_j]G + [d_j]Q$, picked by a few bits of $x(P_i)$. The group is finite, so the walk eventually revisits a point, and from then on it repeats, tracing the shape of the Greek letter $\rho$ in Figure 2.

![A tail of four points P0, P1, P2 and P3 joined by arrows leads into a loop of five points P4 to P8. An arrow from P8 returns to P4, labelled P9 = P4, the collision.](figures/rho-walk.svg)

*Figure 2. A rho-shaped walk: a tail of four points feeds a cycle of five, and the step after $P_8$ lands on $P_4$ again.*

Suppose $P_i = P_j$ with $i \ne j$. Substituting $Q = [k]G$ into both expressions and working modulo $q$, the order of $G$,

$$
\begin{aligned}
[a_i + k b_i]G &= [a_j + k b_j]G,\\
k &\equiv (a_i - a_j)(b_j - b_i)^{-1}.
\end{aligned}
$$

The inverse exists whenever $b_i \ne b_j$, since $q$ is prime; in the rare case $b_i = b_j$ the attacker starts again from a new random point.

A random walk in a set of $q$ points first repeats after about

$$
\sqrt{\pi q / 2} \approx 1.25 \sqrt{q}
$$

steps, the birthday bound. Floyd's tortoise-and-hare method detects the repeat while storing only two points. For a group of order about $2^{256}$ the expected cost is about $2^{128}$ point additions, and that figure is what "128-bit security" means for P-256. Baby-step giant-step needs about the same number of steps but must also store $\sqrt{q}$ points, which for such a group would be $2^{128}$ table entries.

<Quiz id="q3" />

## Distinguished points and parallel rho {#parallel-rho}

Floyd's method is inherently serial: one tortoise and one hare. Real record computations run thousands of walks at once using **distinguished points**, the method that van Oorschot and Wiener set out in their 1999 paper on parallel collision search. A point is distinguished if it has a property that is easy to test and rare, such as an $x$-coordinate that starts with 20 zero bits, so that about one point in a million qualifies.

Each processor starts at its own random combination $[a]G + [b]Q$ and walks with the same step function. When it reaches a distinguished point it sends the point and its $(a, b)$ to a central server and starts a fresh walk. Because the next step depends only on the current point, two walks that meet at any point follow the same path from there on, and both arrive at the same distinguished point. The server notices the repeat and solves for $k$ exactly as above.

![Three walks drawn as chains of small circles. Walk 1 runs alone and ends at a star marked as a distinguished point D1. Walks 2 and 3 start far apart, meet at a shared point and continue as one chain to a second star D2. Arrows from D1 and D2 go to a server box on the right that stores each distinguished point with its a and b. A note says that D2 arriving a second time, with a different b, reveals k.](figures/parallel-rho.svg)

*Figure 3. Parallel rho with distinguished points. The server stores only the stars, and the second arrival at the same star reveals $k$.*

With $M$ processors the work is shared almost perfectly, so the elapsed time falls by nearly a factor of $M$. The only waste is the short stretch each walk travels after a merge before it reaches the next distinguished point. The program runs eight simulated processors on a curve over the prime $p = 2^{32} - 5$ whose group has prime order $q = 4294959973$, and solves 40 random instances.

```python id="rho-core"
def rho(Q, walkers=8):
    def start():                          # a random point P = [a]G + [b]Q
        a, b = rng.getrandbits(40) % q, rng.getrandbits(40) % q
        return [E.add(E.mul(a, G), E.mul(b, Q)), a, b]
    cd = [(rng.getrandbits(40) % q, rng.getrandbits(40) % q) for j in range(20)]
    jumps = [E.add(E.mul(c, G), E.mul(d, Q)) for c, d in cd]
    server, ws, total = {}, [start() for _ in range(walkers)], 0
    while True:
        for w in ws:
            P, a, b = w
            j = P[0] % 20                 # the step depends only on the point
            P, a, b = E.add(P, jumps[j]), (a + cd[j][0]) % q, (b + cd[j][1]) % q
            w[:], total = (P, a, b), total + 1
            if P[0] >> 24 == 0:           # distinguished: top 8 bits of x are 0
                if P in server and server[P][1] != b:
                    a2, b2 = server[P]
                    k = (a2 - a) * pow(b - b2, -1, q) % q
                    return k, total, len(server)
                server[P] = (a, b)
                w[:] = start()
```

<details><summary>Full program: 40 instances on the 32-bit curve</summary>

```python title="rho_dp.py"
# Parallel Pollard rho with distinguished points on a 32-bit curve: eight
# simulated processors walk, and a "server" keeps only distinguished points.
import random
from math import pi, sqrt
from ec import Curve

p, q = 2**32 - 5, 4294959973             # q is the (prime) number of points
E = Curve(p, -3, 31)                      # y^2 = x^3 - 3x + 31 over F_p
G = (0, pow(31, (p + 1) // 4, p))         # the point with x = 0
rng = random.Random(3)

def rho(Q, walkers=8):
    def start():                          # a random point P = [a]G + [b]Q
        a, b = rng.getrandbits(40) % q, rng.getrandbits(40) % q
        return [E.add(E.mul(a, G), E.mul(b, Q)), a, b]
    cd = [(rng.getrandbits(40) % q, rng.getrandbits(40) % q) for j in range(20)]
    jumps = [E.add(E.mul(c, G), E.mul(d, Q)) for c, d in cd]
    server, ws, total = {}, [start() for _ in range(walkers)], 0
    while True:
        for w in ws:
            P, a, b = w
            j = P[0] % 20                 # the step depends only on the point
            P, a, b = E.add(P, jumps[j]), (a + cd[j][0]) % q, (b + cd[j][1]) % q
            w[:], total = (P, a, b), total + 1
            if P[0] >> 24 == 0:           # distinguished: top 8 bits of x are 0
                if P in server and server[P][1] != b:
                    a2, b2 = server[P]
                    k = (a2 - a) * pow(b - b2, -1, q) % q
                    return k, total, len(server)
                server[P] = (a, b)
                w[:] = start()

print("G on curve:", E.on_curve(G), "  [q]G = O:", E.mul(q, G) is None)
print("sqrt(pi q / 2) =", round(sqrt(pi * q / 2)))
runs, stored, ok = [], [], True
for t in range(40):
    k = rng.getrandbits(32) % q           # secret; the attack sees only [k]G
    found, steps, kept = rho(E.mul(k, G))
    ok, runs, stored = ok and found == k, runs + [steps], stored + [kept]
print("40 runs, k recovered every time:", ok)
print("steps: fewest", min(runs), " most", max(runs))
print("average steps:", sum(runs) // 40, " per processor:", sum(runs) // 320)
print("average number of points stored:", sum(stored) // 40)
```

```text output-of="rho_dp"
G on curve: True   [q]G = O: True
sqrt(pi q / 2) = 82137
40 runs, k recovered every time: True
steps: fewest 29094  most 194850
average steps: 88733  per processor: 11091
average number of points stored: 340
```

</details>

Every one of the 40 secrets was recovered. The runs varied widely, from 29094 to 194850 steps, as a birthday process does, and their average of 88733 steps sits close to $\sqrt{\pi q / 2} \approx 82137$. Each of the eight processors did about 11091 of those steps, an eighth of the total. The server held 340 points on average, where a baby-step table for the same group would need $\sqrt{q} \approx 65536$ entries.

## Pohlig-Hellman and the large prime factor {#pohlig-hellman}

The last lines of the [small-curve program](#ecdlp) solved the same ECDLP a second way. The group order is $28 = 4 \cdot 7$. Multiplying $G$ and $Q$ by $28/4 = 7$ moves the problem into the subgroup of order 4, where $k \bmod 4 = 2$ is one of four candidates. Multiplying by $28/7 = 4$ gives $k \bmod 7 = 6$ out of seven candidates. The Chinese remainder theorem joins them into $k = 6$. In general [Pohlig-Hellman](/groups-for-cryptography#pohlig-hellman) splits the problem into one small problem for each prime power dividing the group order, so the cost is governed by the largest prime factor.

For a sense of scale, take a group of smooth order $n = 2^3 \cdot 3 \cdot 5 \cdot 7 \cdot 11 \cdot 13 = 120120$. Pohlig-Hellman spends roughly

$$
\sqrt{2} + \sqrt{3} + \sqrt{5} + \sqrt{7} + \sqrt{11} + \sqrt{13} \approx 15
$$

group operations on the subgroup searches, against $\sqrt{120120} \approx 347$ for rho on the whole group. On a curve whose order is a 256-bit prime, the only subgroup is the whole group, so Pohlig-Hellman gains nothing and the cost is back to $\sqrt{q}$.

This is why curve standards insist that the number of points be $\#E(\mathbb{F}_p) = h \cdot q$ with $q$ a large prime and the **cofactor** $h$ small, and that protocols work inside the subgroup of order $q$.

## Curves with a hidden shortcut {#weak-curves}

Besides curves of smooth order, two families of curves have special structure that turns the ECDLP into something easier. They are rare among random curves, but some of them were once proposed for their speed, so every curve generator must test for them.

**Small embedding degree.** Menezes, Okamoto and Vanstone showed in 1993 that the Weil pairing maps the subgroup $\langle G \rangle$ into the multiplicative group of an extension field $\mathbb{F}_{p^k}$, carrying $Q = [k']G$ to $e(Q, R) = e(G, R)^{k'}$. A curve discrete logarithm becomes a finite-field one, where index calculus applies again. Frey and Rück achieved the same in 1994 with the Tate pairing. The reduction helps only when the field $\mathbb{F}_{p^k}$ is small enough, which depends on the **embedding degree** $k$, the smallest integer with

$$
q \mid p^{k} - 1 .
$$

Supersingular curves over prime fields have embedding degree at most 2, so their 256-bit ECDLP becomes a discrete logarithm in a 512-bit field, which is far easier. For a randomly chosen curve, $k$ is usually about as large as $q$ itself, and $\mathbb{F}_{p^k}$ is too big even to write down.

**Anomalous curves.** Hasse's theorem allows the number of points to equal $p$ exactly (trace $t = p + 1 - \#E = 1$). On such a curve Smart showed in 1999 that the ECDLP can be solved in about $(\log p)^3$ bit operations, essentially instantly.

> [!DEEPER] Going deeper: how Smart's attack works
> Lift the curve and the two points from $\mathbb{F}_p$ to the $p$-adic numbers $\mathbb{Q}_p$. Multiplying the lifted points by $p$ lands them in a subgroup, the kernel of reduction, that behaves like the additive group of $p\mathbb{Z}_p$ through the formal logarithm of the curve. In that additive group, division is easy, so the ratio of the two formal logarithms, reduced modulo $p$, is $k$. The argument needs $\#E = p$ so that multiplication by $p$ sends each point into the kernel; on other curves the same map does not exist. Semaev and Satoh-Araki found equivalent attacks independently at about the same time.

**The checklist.** A curve suitable for cryptography satisfies all of the following.

1. $\#E = h q$ with $q$ a large prime and $h$ small, which stops Pohlig-Hellman.
2. A large embedding degree; $k > 20$ suffices in practice, which stops MOV and Frey-Rück.
3. $\#E \ne p$, which stops Smart's attack.
4. Many standards also ask for a large complex-multiplication discriminant $|D|$, a measure of the curve's extra structure. No attack is known on small $|D|$; the rule is a precaution.

P-256 and Curve25519 meet all four. secp256k1 meets the first three and has $|D| = 3$; this small discriminant is what gives it the fast endomorphism of the [last section](#shamir-glv), and no attack is known that exploits it. The program below runs the first three tests on four toy curves.

<details><summary>Full program: the selection tests on four toy curves</summary>

```python title="checklist.py"
# The curve-selection checks, run on four toy curves.
from ec import Curve

def largest_prime_factor(n):                  # trial division: small n only
    d, last = 2, 1
    while n > 1:
        while n % d == 0:
            n, last = n // d, d
        d += 1
    return last

def embedding_degree(p, q):                   # smallest k with q | p^k - 1
    if p % q == 0:
        return None                           # q = p: no such k exists
    return next(k for k in range(1, q) if pow(p, k, q) == 1)

for p, a, b in [(1019, 2, 30), (1051, 1, 0), (1009, 2, 45), (1019, 2, 28)]:
    n = Curve(p, a, b).count()
    q = largest_prime_factor(n)
    h = n // q                                # the cofactor
    k = embedding_degree(p, q)
    tests = [(h > 8, "large cofactor"), (n == p, "anomalous"),
             (k is not None and k <= 20, "small embedding degree")]
    bad = [why for failed, why in tests if failed]
    print(f"F_{p}, y^2 = x^3 + {a}x + {b}:", f"n = {n} = {h} * {q}, k = {k or 'none'}")
    print("   fails:", ", ".join(bad) if bad else "nothing (at toy size)")
```

```text output-of="checklist"
F_1019, y^2 = x^3 + 2x + 30: n = 1024 = 512 * 2, k = 1
   fails: large cofactor, small embedding degree
F_1051, y^2 = x^3 + 1x + 0: n = 1052 = 4 * 263, k = 2
   fails: small embedding degree
F_1009, y^2 = x^3 + 2x + 45: n = 1009 = 1 * 1009, k = none
   fails: anomalous
F_1019, y^2 = x^3 + 2x + 28: n = 1031 = 1 * 1031, k = 1030
   fails: nothing (at toy size)
```

</details>

| Curve | Points | Largest prime $q$ | Embedding degree | Verdict |
|---|---|---|---|---|
| $y^2 = x^3 + 2x + 30$ over $\mathbb{F}_{1019}$ | 1024 | 2 | 1 | smooth order |
| $y^2 = x^3 + x$ over $\mathbb{F}_{1051}$ | 1052 | 263 | 2 | supersingular, MOV |
| $y^2 = x^3 + 2x + 45$ over $\mathbb{F}_{1009}$ | 1009 | 1009 | none | anomalous |
| $y^2 = x^3 + 2x + 28$ over $\mathbb{F}_{1019}$ | 1031 | 1031 | 1030 | passes |

The anomalous curve has no embedding degree at all, because $q = p$ never divides $p^k - 1$; it falls to a different attack. The last curve passes every test, with an embedding degree of $q - 1$, the largest possible. It is still insecure, but only because it is small.

<Quiz id="q4" />

## How much security the standard curves give {#security-levels}

For a curve that passes the checklist, rho is the best attack known, so the security level is half the bit length of $q$.

| Curve | Size of $q$ | Rho cost |
|---|---|---|
| P-256 | 256 bits | about $2^{128}$ |
| Curve25519 | about 252 bits (field of 255 bits) | about $2^{126}$, rated as 128 bits |
| secp256k1 | 256 bits | about $2^{128}$ |
| P-384 | 384 bits | about $2^{192}$ |
| P-521 | 521 bits | about $2^{260}$ |

The [next chapter](/standard-curves-and-key-sizes) looks at where these curves come from.

The public records show how far rho has been pushed. In 2009 a team solved an ECDLP on a curve over a 112-bit prime field with roughly 200 PlayStation 3 game consoles working together, and in 2017 a 114-bit instance on a pairing-friendly curve was solved with about 2000 processor cores. Both used parallel rho with distinguished points. A 256-bit curve needs about $2^{128 - 56} = 2^{72}$ times the work of the 112-bit record.

The generic attack has also been stable. Apart from constant factors and engineering, nothing better than Pollard's 1978 method is known for well-chosen prime-field curves. Factoring, by contrast, gained the number field sieve around 1993, which is one reason RSA moduli have had to keep growing. Only a large quantum computer running Shor's algorithm, or a new mathematical idea, would change the picture for curves.

<Quiz id="q5" />

## Double-and-add {#double-and-add}

Every elliptic-curve operation a user performs is a scalar multiplication: key generation computes $[k]G$, ECDH computes $[k]Q$ for the other party's point $Q$, and ECDSA computes $[k]G$ with a fresh secret $k$ for every signature. It is the elliptic-curve version of [square-and-multiply](/modular-arithmetic#modexp), with squaring renamed doubling and multiplication renamed addition.

> [!DEFINITION] Left-to-right double-and-add
> Write $k = (k_{n-1} \dots k_1 k_0)_2$ with $k_{n-1} = 1$. Set $R \leftarrow G$. For $i = n-2$ down to 0: set $R \leftarrow [2]R$, and if $k_i = 1$, set $R \leftarrow R + G$. Return $R = [k]G$.

For $k = 13 = (1101)_2$ the loop starts with $R = G$ and sees the bits 1, 0, 1:

1. Bit 1: double to $[2]G$, add to get $[3]G$.
2. Bit 0: double to $[6]G$.
3. Bit 1: double to $[12]G$, add to get $[13]G$.

That is 3 doublings and 2 additions. An $n$-bit scalar always needs $n - 1$ doublings and one addition per 1 bit after the first, about $(n-1)/2$ for a random scalar, so about $1.5n$ operations in total. For $n = 256$ that is 255 doublings and about 127 additions, about 382 group operations. On short Weierstrass curves a doubling costs fewer field multiplications than a general addition, which is one reason so many methods try to replace additions with doublings.

The program runs double-and-add and the [Montgomery ladder](#ladder) for $k = 13$ on a curve with 1031 points and names each intermediate point by its multiple of $G$.

```python title="scalar_trace.py"
# Double-and-add and the Montgomery ladder computing [13]G, step by step.
from ec import Curve

E = Curve(1019, 2, 28)                  # 1031 points, a prime
G = next((x, y) for x in range(1019) for y in range(1019) if E.on_curve((x, y)))
name, R = {None: "O"}, None
for m in range(1, 1031):                # label each point by its multiple
    R = E.add(R, G)
    name[R] = f"{m}G"

bits, R, ops = bin(13)[2:], G, ""
print(f"double-and-add, 13 = {bits} in binary, start R = G")
for bit in bits[1:]:                    # the leading 1 is the start R = G
    R, ops = E.add(R, R), ops + "D"
    if bit == "1":
        R, ops = E.add(R, G), ops + "A"
    print(f"  bit {bit}: R = {name[R]:4s} operations so far {ops}")

R0, R1, same = None, G, True
print("ladder, start (R0, R1) = (O, G)")
for bit in bits:                        # one addition, one doubling per bit
    if bit == "1":
        R0, R1 = E.add(R0, R1), E.add(R1, R1)
    else:
        R0, R1 = E.add(R0, R0), E.add(R0, R1)
    same = same and E.add(R1, E.neg(R0)) == G
    print(f"  bit {bit}: (R0, R1) = ({name[R0]}, {name[R1]})")
print("R1 - R0 = G at every step:", same, "  13G =", R0, " equal:", R0 == R)
```

```text output-of="scalar_trace"
double-and-add, 13 = 1101 in binary, start R = G
  bit 1: R = 3G   operations so far DA
  bit 0: R = 6G   operations so far DAD
  bit 1: R = 13G  operations so far DADDA
ladder, start (R0, R1) = (O, G)
  bit 1: (R0, R1) = (1G, 2G)
  bit 1: (R0, R1) = (3G, 4G)
  bit 0: (R0, R1) = (6G, 7G)
  bit 1: (R0, R1) = (13G, 14G)
R1 - R0 = G at every step: True   13G = (211, 669)  equal: True
```

![Two tables, one above the other, for the scalar 13, binary 1101. The upper table is double-and-add: start R = G, then bit 1 gives D A and R = 3G, bit 0 gives D and R = 6G, bit 1 gives D A and R = 13G. Below it, the operation strip reads D A, D, D A, with blocks of uneven length. The lower table is the Montgomery ladder: start (O, G), then bits 1, 1, 0, 1 give (G, 2G), (3G, 4G), (6G, 7G) and (13G, 14G), each with the operations A D. Its strip has four equal blocks. A note says R1 minus R0 equals G in every row.](figures/trace-13.svg)

*Figure 4. The two methods on $k = 13$. Double-and-add does a different amount of work for each bit; the ladder does the same work for every bit.*

## Reading the key from a power trace {#spa}

Double-and-add branches on the secret. A 0 bit costs one doubling and a 1 bit costs a doubling and an addition, and the two operations take different times and draw different patterns of current. An attacker who records one power or electromagnetic trace of the computation sees the sequence D A D D A. Each D starts a new bit and an A right after it marks a 1, so the bits after the leading 1 are 1, 0, 1 and $k = 1101_2$. This is **simple power analysis** (SPA), and it needs only one trace. The same leak shows up in timing. The [hardware-security chapter on SPA](/simple-power-analysis) builds the attack on a simulated device, and [the chapter on public-key hardware](/public-key-operations-in-hardware#ecc) shows the same pattern in a hardware multiplier.

The fix is to make the sequence of operations independent of the key.

<Quiz id="q6" />

## The Montgomery ladder {#ladder}

Peter Montgomery described the ladder in 1987, in a paper about speeding up factoring with elliptic curves. It keeps two points and does exactly one addition and one doubling for every bit, whatever the bit is.

> [!DEFINITION] The Montgomery ladder
> Set $R_0 \leftarrow \mathcal{O}$ and $R_1 \leftarrow G$. For $i = n-1$ down to 0:
> - if $k_i = 0$: $R_1 \leftarrow R_0 + R_1$ and $R_0 \leftarrow [2]R_0$;
> - if $k_i = 1$: $R_0 \leftarrow R_0 + R_1$ and $R_1 \leftarrow [2]R_1$.
>
> Return $R_0 = [k]G$.

The ladder keeps the **invariant** $R_1 - R_0 = G$. It holds at the start, and each branch preserves it: with $R_1 = R_0 + G$, a 0 bit gives the pair $([2]R_0, [2]R_0 + G)$ and a 1 bit gives $([2]R_0 + G, [2]R_0 + [2]G)$. If $R_0 = [m]G$ before a step, it is $[2m + k_i]G$ after, which is how reading the bits from the top builds $k$. The trace above shows it for 13: $(\mathcal{O}, G)$, then $(G, [2]G)$, $([3]G, [4]G)$, $([6]G, [7]G)$ and $([13]G, [14]G)$, and the two points always differ by $G$.

**Why the invariant matters.** Because the difference of the two points is always the known point $G$, the ladder can work with $x$-coordinates alone. Given $x(R_0)$, $x(R_1)$ and $x(R_1 - R_0) = x(G)$, a **differential addition** formula gives $x(R_0 + R_1)$ without ever computing a $y$-coordinate. The formulas are especially clean on a **Montgomery curve** $By^2 = x^3 + Ax^2 + x$, written with the coordinate $u$ in place of $x$ and in projective form $(U : W)$ with $u = U/W$, which avoids every field inversion until the end. One ladder step, a differential addition and a doubling together, costs

$$
5M + 4S + 1D,
$$

five field multiplications, four squarings and one multiplication by the small constant $(A + 2)/4$. Curve25519 has $A = 486662$, so that constant is $(486662 + 2)/4 = 121666$.

X25519, the Diffie-Hellman function on Curve25519, runs 255 ladder steps. Taking a squaring as about $0.8M$ and the multiplication by 121666 as nearly free, that is about $255 \times (5 + 4 \times 0.8) \approx 2100$ field multiplications for a whole key exchange, with no inversions inside the loop. This small, regular cost is why X25519 fits comfortably in TLS on microcontrollers.

<Quiz id="q7" />

## A constant-time swap {#cswap}

The ladder's two branches do the same operations on swapped arguments, so a branch on $k_i$ would still leak through the branch predictor and through which memory is touched. X25519 removes the branch. Before each step it conditionally swaps $R_0$ and $R_1$ with arithmetic, runs one fixed step, and swaps back. With the bit $k_i \in \{0, 1\}$,

$$
\begin{aligned}
\mathit{mask} &= -k_i \quad (\text{all zeros or all ones}),\\
t &= \mathit{mask} \wedge (R_0 \oplus R_1),\\
R_0 &\leftarrow R_0 \oplus t, \qquad R_1 \leftarrow R_1 \oplus t .
\end{aligned}
$$

When $k_i = 0$ the mask is zero, $t = 0$ and nothing changes. When $k_i = 1$ the mask is all ones, $t = R_0 \oplus R_1$, and the XORs exchange the two values. The same instructions run on the same memory either way. RFC 7748 merges the swap back with the next swap forward, so each step does one swap on the XOR of consecutive bits.

```python id="x25519-ladder"
def cswap(bit, x, y):                           # swap when bit = 1, no branch
    mask = -bit                                 # 0, or all ones when bit = 1
    t = mask & (x ^ y)
    return x ^ t, y ^ t

def ladder(k, u):
    x1, x2, z2, x3, z3, swap = u, 1, 0, u, 1, 0 # R0 = O = (1:0), R1 = (u:1)
    for i in reversed(range(255)):
        bit = (k >> i) & 1
        x2, x3 = cswap(swap ^ bit, x2, x3)
        z2, z3 = cswap(swap ^ bit, z2, z3)
        swap = bit
        a, b, c, d = x2 + z2, x2 - z2, x3 + z3, x3 - z3
        aa, bb = a * a % p, b * b % p           # 2 squarings
        da, cb, e = d * a % p, c * b % p, aa - bb   # 2 multiplications
        x3, z3 = (da + cb) ** 2 % p, x1 * (da - cb) ** 2 % p   # 2S + 1M
        x2, z2 = aa * bb % p, e * (bb + A24 * e) % p           # 2M + 1D
    x2, x3 = cswap(swap, x2, x3)
    z2, z3 = cswap(swap, z2, z3)
    return x2 * pow(z2, p - 2, p) % p           # back to u = X / Z
```

```text output-of="x25519"
RFC 7748 5.2 vector: True
Alice's public key: 8520f0098930a754 ... True
Bob's public key:   de9edb7d7b7dc1b4 ... True
shared secret:      4a5d9d5ba4ce2de1 ... True
```

<details><summary>Full program: X25519 with the RFC 7748 test vectors</summary>

```python title="x25519.py"
# X25519 from RFC 7748: the x-only Montgomery ladder with a conditional swap.
# A toy for learning: Python integers do not run in constant time, so real
# systems use a vetted library.
p = 2**255 - 19
A24 = (486662 + 2) // 4                         # 121666, the constant D

def cswap(bit, x, y):                           # swap when bit = 1, no branch
    mask = -bit                                 # 0, or all ones when bit = 1
    t = mask & (x ^ y)
    return x ^ t, y ^ t

def ladder(k, u):
    x1, x2, z2, x3, z3, swap = u, 1, 0, u, 1, 0 # R0 = O = (1:0), R1 = (u:1)
    for i in reversed(range(255)):
        bit = (k >> i) & 1
        x2, x3 = cswap(swap ^ bit, x2, x3)
        z2, z3 = cswap(swap ^ bit, z2, z3)
        swap = bit
        a, b, c, d = x2 + z2, x2 - z2, x3 + z3, x3 - z3
        aa, bb = a * a % p, b * b % p           # 2 squarings
        da, cb, e = d * a % p, c * b % p, aa - bb   # 2 multiplications
        x3, z3 = (da + cb) ** 2 % p, x1 * (da - cb) ** 2 % p   # 2S + 1M
        x2, z2 = aa * bb % p, e * (bb + A24 * e) % p           # 2M + 1D
    x2, x3 = cswap(swap, x2, x3)
    z2, z3 = cswap(swap, z2, z3)
    return x2 * pow(z2, p - 2, p) % p           # back to u = X / Z


def x25519(scalar, u):                          # byte strings in, bytes out
    k = int.from_bytes(scalar, "little")
    k = (k & ~7 & ~(1 << 255)) | (1 << 254)     # clamp the scalar
    u = int.from_bytes(u, "little") & ((1 << 255) - 1)
    return ladder(k, u % p).to_bytes(32, "little")


h = bytes.fromhex
base = (9).to_bytes(32, "little")
# RFC 7748, Section 5.2, first test vector
out = x25519(h("a546e36bf0527c9d3b16154b82465edd62144c0ac1fc5a18506a2244ba449ac4"),
             h("e6db6867583030db3594c1a424b15f7c726624ec26b3353b10a903a6d0ab1c4c"))
print("RFC 7748 5.2 vector:", out.hex() ==
      "c3da55379de9c6908e94ea4df28d084f32eccf03491c71f754b4075577a28552")
# RFC 7748, Section 6.1: Alice and Bob
a = h("77076d0a7318a57d3c16c17251b26645df4c2f87ebc0992ab177fba51db92c2a")
b = h("5dab087e624a8a4b79e17f8b83800ee66f3bb1292618b6fd1c2f8b27ff88e0eb")
A, B = x25519(a, base), x25519(b, base)
print("Alice's public key:", A.hex()[:16], "...", A.hex() ==
      "8520f0098930a754748b7ddcb43ef75a0dbf3a0d26381af4eba4a98eaa9b4e6a")
print("Bob's public key:  ", B.hex()[:16], "...", B.hex() ==
      "de9edb7d7b7dc1b4d35b61c2ece435373f8343c85b78674dadfc7e146f882b4f")
s1, s2 = x25519(a, B), x25519(b, A)
print("shared secret:     ", s1.hex()[:16], "...", s1 == s2 and s1.hex() ==
      "4a5d9d5ba4ce2de1728e3bf480350f25e07e21c947d19e3376f09b3c1e161742")
```

</details>

The ladder reproduces the test vector of RFC 7748 and the published key exchange between Alice and Bob, and both parties derive the same shared secret. Python's big integers take time that depends on their values, so this code only shows the structure; a constant-time implementation also uses fixed-size field arithmetic. The [constant-time programming chapter](/constant-time-programming#select) covers masks and branch-free selection in C.

## Statistics across many traces {#dpa}

A constant-time ladder defeats SPA, because every trace shows the same sequence of operations. It does not stop **differential power analysis** (DPA). The values being processed still affect the power drawn, by tiny amounts, and an attacker who collects thousands of traces with the same secret $k$ can correlate them with predictions for each guess of a key bit and pick the guess that fits.

The defence is to make the intermediate values different in every run, so that statistics across runs average out.

- **Scalar blinding.** Pick a random $r$ of, say, 64 bits and compute $[k + rq]G$. Because $[q]G = \mathcal{O}$, this equals $[k]G$, but the bits actually processed change every time.
- **Point blinding.** Add a random point $R$ with a known multiple $[k]R$ (kept up to date between runs), compute $[k](G + R)$ and subtract $[k]R$ at the end.

Smart cards and hardware security modules combine these with the constant-time ladder, along with projective coordinates randomised by a factor $z$, since $(X : Z)$ and $(zX : zZ)$ are the same point. Faults are a separate threat: an attacker who disturbs the computation can push it onto a weaker curve, as the [fault-attack chapter](/fault-attacks-on-rsa-and-ecc#invalid-curve) shows.

## Windows and signed digits {#windows}

When the scalar is public, as in signature verification, leaking it does no harm, and faster methods become safe to use. They all reduce the number of additions; the doublings stay at about one per bit.

**Fixed windows.** Write $k = \sum_i d_i 2^{wi}$ with digits $d_i$ of $w$ bits. Precompute the multiples $G, [2]G, \dots, [2^w - 1]G$, which costs $2^w - 2$ additions and stores $2^w - 1$ points. Then process one digit at a time: $R \leftarrow [2^w]R + [d_i]G$, which is $w$ doublings and one table lookup and addition. For a $b$-bit scalar this is $b - w$ doublings and at most $\lceil b/w \rceil - 1$ additions. With $b = 256$ and $w = 4$: 14 precomputation additions, a table of 15 points, 252 doublings and at most 63 additions, against 255 and about 127 for double-and-add.

**Signed digits.** Negating a point is free on a curve, because $-P = (x, -y)$, so subtracting costs the same as adding. That allows the digit $-1$, written $\bar{1}$. The **non-adjacent form** (NAF) of $k$ uses digits $\{-1, 0, 1\}$ with no two adjacent nonzero digits. Every integer has exactly one NAF, and no signed binary form has fewer nonzero digits. For $31 = (11111)_2$, the NAF is $1\,0\,0\,0\,0\,\bar{1}$, since $31 = 32 - 1$: two nonzero digits instead of five, so one subtraction replaces four additions. On average a third of the NAF digits are nonzero, against half of the binary digits, so the NAF needs about a third fewer additions.

The **width-$w$ NAF** goes further: its nonzero digits are odd and at most $2^{w-1} - 1$ in absolute value, and any $w$ consecutive digits contain at most one nonzero digit. The table holds the $2^{w-2}$ odd multiples $G, [3]G, \dots, [2^{w-1}-1]G$ (their negatives are free), and about one digit in $w + 1$ is nonzero. For a 256-bit scalar with $w = 5$ that predicts about $256/6 \approx 43$ additions, against about 85 for the NAF and 127 for plain binary. The program recodes 2000 random 256-bit scalars and counts.

```text output-of="naf"
31 in binary: 1 1 1 1 1   NAF: 1 0 0 0 0 -1
NAF digits read back: 31
average additions for a 256-bit scalar:
  binary    127.6
  NAF       85.1   table: 1 point(s)
  w = 4 NAF 50.8   table: 4 point(s)
  w = 5 NAF 42.2   table: 8 point(s)
```

<details><summary>Full program: NAF and width-w NAF</summary>

```python title="naf.py"
# Signed digits: NAF and width-w NAF, and how many additions they need.
import random

def wnaf(k, w):                          # w = 2 gives the ordinary NAF
    digits = []                          # least significant digit first
    while k:
        d = 0
        if k & 1:
            d = k % (1 << w)             # k mod 2^w ...
            if d >= 1 << (w - 1):
                d -= 1 << w              # ... taken in (-2^(w-1), 2^(w-1))
            k -= d
        digits.append(d)
        k >>= 1
    return digits[::-1]

show = lambda ds: " ".join("-1" if d == -1 else str(d) for d in ds)
naf31 = wnaf(31, 2)
print("31 in binary:", show(map(int, bin(31)[2:])), "  NAF:", show(naf31))
print("NAF digits read back:", sum(d << i for i, d in enumerate(naf31[::-1])))

rng = random.Random(256)
ks = [rng.getrandbits(256) | 1 << 255 for _ in range(2000)]  # 256-bit
print("average additions for a 256-bit scalar:")
print("  binary   ", round(sum(bin(k).count("1") - 1 for k in ks) / 2000, 1))
for w in (2, 4, 5):
    adds = sum(sum(d != 0 for d in wnaf(k, w)) - 1 for k in ks) / 2000
    label = "NAF" if w == 2 else f"w = {w} NAF"
    print(f"  {label:9s}", round(adds, 1), f"  table: {1 << (w - 2)} point(s)")
```

</details>

| Method (256-bit scalar) | Doublings | Additions | Points stored | Constant time |
|---|---|---|---|---|
| Double-and-add | 255 | about 127 | 1 | no |
| Montgomery ladder | 255 | 255 | 2 | yes |
| Fixed window, $w = 4$ | 252 | about 63 | 15 | no |
| NAF | about 255 | about 85 | 1 | no |
| Width-4 NAF | about 255 | about 51 | 4 | no |

Only the ladder is constant time by construction. The others branch on digits or look up a table at a key-dependent position, so on secret scalars they need extra countermeasures (fixed digit schedules, scanning the whole table, blinding), and on public scalars they can be used as they are.

<Quiz id="q8" />

## Two scalars at once, and curve endomorphisms {#shamir-glv}

**Shamir's trick.** Verifying an ECDSA signature computes $[a]G + [b]Q$ for public $a$ and $b$. Computing the two products separately and adding costs two full chains of doublings. Shamir's trick runs one chain for both. Precompute the table $\{G, Q, G + Q\}$, scan the bits of $a$ and $b$ together from the top, double once per position, and add $G$, $Q$ or $G + Q$ according to the pair of bits. For 256-bit scalars that halves the doublings, from 510 to 255.

**The GLV method.** Some curves have an **endomorphism**, a map $\phi$ from the curve to itself that respects addition and is cheap to compute, with $\phi(P) = [\lambda]P$ for a fixed integer $\lambda$. Gallant, Lambert and Vanstone showed in 2001 how to use it. Split the scalar as

$$
k \equiv k_1 + k_2 \lambda \pmod q,
$$

with $k_1$ and $k_2$ each about half as long as $q$, found by a short computation with the extended Euclidean algorithm. Then $[k]G = [k_1]G + [k_2]\phi(G)$, a two-scalar multiplication with half-length scalars, which Shamir's trick finishes with about half the doublings.

secp256k1, the curve $y^2 = x^3 + 7$ of Bitcoin, has such a map. Let $\beta$ be a cube root of unity modulo $p$, an element with $\beta^3 = 1$ and $\beta \ne 1$. Then

$$
\phi(x, y) = (\beta x, y)
$$

sends points to points, because $(\beta x)^3 + 7 = x^3 + 7$. It multiplies every point of the subgroup by a cube root of unity $\lambda$ modulo $q$. P-256 has the term $-3x$ in its equation, which this map would change, and it has no useful endomorphism. The program below finds $\beta$ and $\lambda$ from scratch, splits a random 256-bit scalar and counts operations.

<details><summary>Full program: the GLV split on secp256k1, with Shamir's trick</summary>

```python title="secp256k1.py"
# The curve secp256k1 from SEC 2: y^2 = x^3 + 7 over F_p, with a base point G
# of prime order n. Importing this module checks G and n.
from ec import Curve

p = 2**256 - 2**32 - 977
n = 0xFFFFFFFFFFFFFFFFFFFFFFFFFFFFFFFEBAAEDCE6AF48A03BBFD25E8CD0364141
G = (int("79BE667EF9DCBBAC55A06295CE870B07029BFCDB2DCE28D959F2815B16F81798", 16),
     int("483ADA7726A3C4655DA4FBFC0E1108A8FD17B448A68554199C47D08FFB10D4B8", 16))
E = Curve(p, 0, 7)
assert E.on_curve(G) and E.mul(n, G) is None


def cube_root_of_one(m):                 # a cube root of 1 other than 1, mod m
    for g in range(2, 100):
        r = pow(g, (m - 1) // 3, m)
        if r != 1:
            return r
```

```python title="glv.py"
# The GLV endomorphism of secp256k1 and Shamir's trick, with operation counts.
import random
from secp256k1 import E, G, n, p, cube_root_of_one

beta = cube_root_of_one(p)                        # beta^3 = 1 mod p
phi = lambda P: (beta * P[0] % p, P[1])           # (x, y) -> (beta x, y)
lam = next(l for l in (cube_root_of_one(n), cube_root_of_one(n) ** 2 % n)
           if E.mul(l, G) == phi(G))              # the one matching beta
ok = E.on_curve(phi(G)) and E.mul(lam, G) == phi(G)
print("phi(G) is on the curve and equals [lambda]G:", ok)

r0, r1, t0, t1 = n, lam, 0, 1                     # Euclid on (n, lambda):
while r1 * r1 >= n:                               # each r = s n + t lambda
    qt = r0 // r1
    r0, r1, t0, t1 = r1, r0 - qt * r1, t1, t0 - qt * t1
qt = r0 // r1                                     # one step past sqrt(n)
a1, b1, a2, b2 = r1, -t1, r0 - qt * r1, -(t0 - qt * t1)
if a2 * a2 + b2 * b2 > r0 * r0 + t0 * t0:
    a2, b2 = r0, -t0                              # keep the shorter vector

k = random.Random(2001).getrandbits(256) % n
c1, c2 = (b2 * k + n // 2) // n, (-b1 * k + n // 2) // n   # rounded
k1, k2 = k - c1 * a1 - c2 * a2, -c1 * b1 - c2 * b2
print("k  has", k.bit_length(), "bits; k1 and k2 have",
      abs(k1).bit_length(), "and", abs(k2).bit_length(), "bits")
print("k1 + k2 lambda = k (mod n):", (k1 + k2 * lam - k) % n == 0)


def shamir(u, P, v, Q):                           # [u]P + [v]Q, one doubling chain
    table = {(1, 0): P, (0, 1): Q, (1, 1): E.add(P, Q)}
    R, dbl, add = None, 0, 0
    for i in reversed(range(max(u.bit_length(), v.bit_length()))):
        if R is not None:
            R, dbl = E.add(R, R), dbl + 1
        bits = ((u >> i) & 1, (v >> i) & 1)
        if bits != (0, 0):
            add += R is not None                  # the first one is a copy
            R = E.add(R, table[bits])
    return R, dbl, add

P1 = G if k1 > 0 else E.neg(G)                    # absorb the signs
P2 = phi(G) if k2 > 0 else E.neg(phi(G))
R, dbl, add = shamir(abs(k1), P1, abs(k2), P2)
print("double-and-add on k:", k.bit_length() - 1, "doublings,",
      bin(k).count("1") - 1, "additions")
print("GLV + Shamir:       ", dbl, "doublings,", add, "additions")
print("same point as [k]G:", R == E.mul(k, G))
```

```text output-of="glv"
phi(G) is on the curve and equals [lambda]G: True
k  has 256 bits; k1 and k2 have 125 and 127 bits
k1 + k2 lambda = k (mod n): True
double-and-add on k: 255 doublings, 112 additions
GLV + Shamir:        126 doublings, 95 additions
same point as [k]G: True
```

</details>

The two half scalars have 125 and 127 bits, and the doublings fall from 255 to 126. In complete implementations the gain is smaller than these counts suggest, because the split and the larger table cost something, and secp256k1 scalar multiplication with the endomorphism is roughly a third faster than without it. Galbraith, Lin and Scott extended the idea in 2009 to curves over extension fields $\mathbb{F}_{p^2}$, where suitable endomorphisms exist for many more curves.

**Fixed-base tables.** When the point is always the same base point $G$, as in key generation, signing and computing one's own Diffie-Hellman share, a library can precompute $[2^i]G$ or a larger **comb** table of sums of such multiples once, offline. Comb methods with $w$ rows then need only about $n/w$ additions and $n/w$ doublings online. Libraries such as libsecp256k1 ship such tables for $G$.

## A last exercise {#exercise}

Run the Montgomery ladder by hand for $k = 11$, writing each pair as multiples of $G$, and check the invariant at every step. Then say which operations an SPA attacker would see.

> [!SOLUTION] Show solution
>
> 1. In binary, $11 = (1011)_2$. Start with $(R_0, R_1) = (\mathcal{O}, G)$.
> 2. Bit 1: $R_0 \leftarrow \mathcal{O} + G = G$, $R_1 \leftarrow [2]G$. The pair is $(G, [2]G)$.
> 3. Bit 0: $R_1 \leftarrow G + [2]G = [3]G$, $R_0 \leftarrow [2]G$. The pair is $([2]G, [3]G)$.
> 4. Bit 1: $R_0 \leftarrow [2]G + [3]G = [5]G$, $R_1 \leftarrow [6]G$. The pair is $([5]G, [6]G)$.
> 5. Bit 1: $R_0 \leftarrow [5]G + [6]G = [11]G$, $R_1 \leftarrow [12]G$. The pair is $([11]G, [12]G)$.
> 6. In every pair $R_1 - R_0 = G$, and the result is $R_0 = [11]G$. Each of the four steps is one addition and one doubling, so the attacker sees A D A D A D A D and learns only that the scalar has four bits.
