---
title: "Standard Curves, Modern Curves and Key Sizes"
slug: "standard-curves-and-key-sizes"
date: "2026-12-24"
updated: "2026-12-24"
description: "The elliptic curves that real systems use and why: the NIST prime curves and their seeds, Curve25519 and X25519 with clamping, Edwards curves and Ed25519, cofactors and Ristretto, secp256k1, quadratic twists and the SafeCurves criteria, and how elliptic-curve key sizes compare with RSA and AES, today and against quantum computers."
tags: [cryptography, elliptic-curves, p-256, curve25519, x25519, ed25519, edwards-curves, secp256k1, safecurves, key-sizes, post-quantum]
series: "cryptography"
series_order: 36
teaches: [crypto-curve-forms, crypto-nist-prime-curves, crypto-nist-curve-seeds, crypto-brainpool-curves, crypto-curve25519, crypto-x25519, crypto-x25519-clamping, crypto-curve448, crypto-elligator, crypto-edwards-complete-addition, crypto-ed25519-curve, crypto-cofactor-problem, crypto-ristretto, crypto-secp256k1, crypto-pairing-friendly-curves, crypto-quadratic-twist, crypto-twist-security, crypto-safecurves, crypto-curve-recommendations, crypto-equivalent-key-sizes, crypto-key-size-horizons, crypto-quantum-threat-to-public-keys, crypto-harvest-now-decrypt-later, crypto-ecc-efficiency, crypto-ecc-implementation-failures, crypto-point-validation]
mentions: [dual-ec-drbg, glv-endomorphism, ecdsa-nonce-reuse, rfc-6979, bls-signatures, mov-attack, extended-edwards-coordinates, decaf, shor-algorithm, grover-algorithm, ml-kem, tls-1-3, wireguard, invalid-curve-attack, minerva-attack, pohlig-hellman]
prerequisites: [elliptic-curves, ecdlp-and-scalar-multiplication, finite-fields, groups-for-cryptography, rsa, primality-testing-and-factoring, hash-functions-and-merkle-damgard]
merged_from: []
---

The previous two chapters built elliptic-curve groups and showed why their discrete logarithm problem is hard. A protocol designer still has to pick one curve, and two curves of the same size can differ in speed, in how easy they are to implement without leaks, in how far anyone trusts their constants, and in which mistakes they forgive. This chapter covers the deployed curves (the NIST curves, Curve25519 and its Edwards twin, Curve448, secp256k1), the criteria for judging them, and how long a key must be, compared with RSA and AES, now and against a quantum computer.

**Prerequisites:** [elliptic curves over finite fields](/elliptic-curves), [the elliptic-curve discrete logarithm and scalar multiplication](/ecdlp-and-scalar-multiplication) including the Montgomery ladder and Pohlig-Hellman, [finite fields](/finite-fields), [groups](/groups-for-cryptography), [RSA](/rsa) and [factoring](/primality-testing-and-factoring).

## A family tree of curve shapes {#family}

Every elliptic curve over a field $\mathbb{F}_p$ with $p > 3$ can be written in **short Weierstrass form** $y^2 = x^3 + ax + b$, as in the earlier chapters. Two other shapes describe some of the same curves with different coordinates, and they matter because their formulas are faster or safer.

- A **Montgomery curve** is $Bv^2 = u^3 + Au^2 + u$. Scalar multiplication can use only the $u$-coordinate, through the Montgomery ladder, which does the same work for every bit of the key.
- A **twisted Edwards curve** is $ax^2 + y^2 = 1 + dx^2y^2$ with $a, d \ne 0$ and $a \ne d$ (the case $a = 1$ is a plain Edwards curve). Its addition law can be made *complete*: one formula, valid for every pair of points.

Not every curve has these shapes. A Montgomery or twisted Edwards curve always has a point of order 2 and a number of points divisible by 4, so a prime-order curve such as P-256 or secp256k1 stays in Weierstrass form. Curves that do have the other shapes pay with a small **cofactor**: the group has order $hq$ with $q$ a large prime and $h$ equal to 4 or 8, and that small factor causes problems of its own, discussed [below](#cofactor).

![A tree. At the top, short Weierstrass y squared equals x cubed plus a x plus b. Three branches go down: Montgomery v squared equals u cubed plus A u squared plus u, with an x-only ladder and cofactor 4 or 8; Weierstrass curves used as they are, P-256, P-384, P-521 and secp256k1; and twisted Edwards a x squared plus y squared equals 1 plus d x squared y squared, with complete addition. Under Montgomery sit Curve25519 and Curve448 for X25519 and X448; under twisted Edwards sit Ed25519 and Ed448 for signatures. A dashed double arrow between the two bottom boxes reads birational map, same group.](figures/curve-family.svg)

*Figure 1. The curve shapes in use and the standard curves of each shape.*

## The NIST prime curves {#nist}

In 2000 NIST published five curves over prime fields in FIPS 186-2, with primes of 192, 224, 256, 384 and 521 bits. The last three, P-256, P-384 and P-521, are the ones in wide use. P-256, also called secp256r1, is the most common curve in TLS certificates, and it was part of the American government's former Suite B and is used in PIV smart cards. Its definition is

$$
\begin{aligned}
y^2 &= x^3 - 3x + b \pmod p, \\
p &= 2^{256} - 2^{224} + 2^{192} + 2^{96} - 1 ,
\end{aligned}
$$

where $b$ is a 256-bit constant whose origin is the subject of the [next section](#seeds). The group has prime order $n$ of 256 bits (cofactor 1), so the best known attack, Pollard's rho, needs about $\sqrt{n} \approx 2^{128}$ steps. That is 128-bit security. P-384 gives 192-bit security and P-521 about 260 bits; P-521 uses the Mersenne prime $2^{521} - 1$.

Both constants were chosen for speed.

**The prime.** $p$ is a *generalised Mersenne prime*, a sum of a few powers of two. Since $p \equiv 0 \pmod p$, the top power can be replaced by the lower ones:

$$
2^{256} \equiv 2^{224} - 2^{192} - 2^{96} + 1 \pmod p .
$$

A 512-bit product of two field elements can therefore be reduced by adding and subtracting shifted copies of its own 32-bit words, with no division at all. Generic primes need a full division or Montgomery multiplication.

**The coefficient $a = -3$.** Doubling a point needs the slope $\lambda = (3x_1^2 + a)/(2y_1)$. With $a = -3$ the numerator factors as $3(x_1^2 - 1) = 3(x_1 - 1)(x_1 + 1)$. In the projective coordinates that real code uses, this turns a squaring and a multiplication by $a$ into a single multiplication, saving one field multiplication in every doubling. A curve can be rewritten with $a = -3$ whenever $-3/a$ is a fourth power in $\mathbb{F}_p$, and restricting to such curves is not known to cost any security.

The program in the box checks that each standard prime has the form its name promises and is prime, using the Miller-Rabin test from [the primality chapter](/primality-testing-and-factoring).

<details><summary>Program: the standard primes and their forms</summary>

```python title="primes.py"
# The primes behind the standard curves: their special form, and a check that
# each is prime (Miller-Rabin with 20 fixed bases). For learning only.
def is_prime(n):
    d, s = n - 1, 0
    while d % 2 == 0:
        d, s = d // 2, s + 1
    for a in range(2, 22):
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

if __name__ == "__main__":
    PRIMES = {"P-256": 2**256 - 2**224 + 2**192 + 2**96 - 1, "P-384": 2**384 - 2**128 - 2**96 + 2**32 - 1,
              "P-521": 2**521 - 1, "secp256k1": 2**256 - 2**32 - 977,
              "Curve25519": 2**255 - 19, "Curve448": 2**448 - 2**224 - 1}
    for name, p in PRIMES.items():
        print(f"{name:10} {p.bit_length()} bits  prime: {is_prime(p)}")
    below = next(k for k in range(1, 100) if is_prime(2**255 - k))
    print("largest prime below 2^255 is 2^255 -", below)
```

```text output-of="primes"
P-256      256 bits  prime: True
P-384      384 bits  prime: True
P-521      521 bits  prime: True
secp256k1  256 bits  prime: True
Curve25519 255 bits  prime: True
Curve448   448 bits  prime: True
largest prime below 2^255 is 2^255 - 19
```

</details>

## Where the NIST constants came from {#seeds}

The coefficient $b$ of P-256 was not chosen by hand. The standard publishes a 160-bit **seed**, and $b$ follows from it: hash the seed and the seed plus one with SHA-1, join the outputs into a 256-bit number $c$, and require $b^2 c \equiv -27 \pmod p$. The program below repeats the computation.

```python id="p256-seed"
p = 2**256 - 2**224 + 2**192 + 2**96 - 1
b = int("5ac635d8aa3a93e7b3ebbd55769886bc651d06b0cc53b0f63bce3c3e27d2604b", 16)
seed = bytes.fromhex("c49d360886e704936a6678e1139d26b7819f7e90")

w0 = int.from_bytes(hashlib.sha1(seed).digest(), "big") % 2**95   # 95 low bits
s1 = ((int.from_bytes(seed, "big") + 1) % 2**160).to_bytes(20, "big")
c = (w0 << 160) | int.from_bytes(hashlib.sha1(s1).digest(), "big")
print("b*b*c = -27 (mod p):", (b * b * c + 27) % p == 0)
```

The full program in the box below also checks that the published base point $G$ lies on the curve and that $nG$ is the point at infinity, which confirms the group order. All three checks print True.

<details><summary>Full program: the seed, the base point and its order</summary>

```python title="p256.py"
# P-256 from its published parameters: the seed procedure, the base point and its
# order, checked with SHA-1 from hashlib. For learning only.
import hashlib
p = 2**256 - 2**224 + 2**192 + 2**96 - 1
b = int("5ac635d8aa3a93e7b3ebbd55769886bc651d06b0cc53b0f63bce3c3e27d2604b", 16)
G = (int("6b17d1f2e12c4247f8bce6e563a440f277037d812deb33a0f4a13945d898c296", 16),
     int("4fe342e2fe1a7f9b8ee7eb4a7c0f9e162bce33576b315ececbb6406837bf51f5", 16))
n = int("ffffffff00000000ffffffffffffffffbce6faada7179e84f3b9cac2fc632551", 16)
seed = bytes.fromhex("c49d360886e704936a6678e1139d26b7819f7e90")

w0 = int.from_bytes(hashlib.sha1(seed).digest(), "big") % 2**95   # 95 low bits
s1 = ((int.from_bytes(seed, "big") + 1) % 2**160).to_bytes(20, "big")
c = (w0 << 160) | int.from_bytes(hashlib.sha1(s1).digest(), "big")
print("b*b*c = -27 (mod p):", (b * b * c + 27) % p == 0)

def add(P, Q):                       # affine addition, None is the point at infinity
    if P is None or Q is None:
        return P or Q
    if P[0] == Q[0] and (P[1] + Q[1]) % p == 0:
        return None
    if P == Q:
        lam = 3 * (P[0] - 1) * (P[0] + 1) * pow(2 * P[1], -1, p)    # a = -3
    else:
        lam = (Q[1] - P[1]) * pow(Q[0] - P[0], -1, p)
    x = (lam * lam - P[0] - Q[0]) % p
    return x, (lam * (P[0] - x) - P[1]) % p

def mul(k, P):                       # double-and-add, left to right
    R = None
    for bit in bin(k)[2:]:
        R = add(R, R)
        if bit == "1":
            R = add(R, P)
    return R

x, y = G
print("G on the curve:", (y * y - (x**3 - 3 * x + b)) % p == 0)
print("n*G = infinity:", mul(n, G) is None, " order bits:", n.bit_length())
```

```text id="p256-out"
b*b*c = -27 (mod p): True
G on the curve: True
n*G = infinity: True  order bits: 256
```

</details>

The procedure proves less than it seems. It shows that $b$ came out of SHA-1 applied to the seed, so nobody could have picked $b$ directly. It says nothing about how the seed was picked. The seeds were reportedly supplied by the NSA and never explained. Someone who knew of a weakness shared by a rare class of curves could have hashed seed after seed until one landed in that class. No such weakness is known, and decades of study have found nothing wrong with P-256. Trust fell sharply all the same after the Dual_EC_DRBG random number generator, also standardised by NIST with NSA constants, turned out to allow a backdoor. That history is one reason TLS 1.3, WireGuard and Signal prefer Curve25519 and Ed25519 where they have a choice.

The German **Brainpool** curves (BSI, 2005) answered the same worry with constants derived from the digits of $\pi$ and $e$, numbers that nobody can tune. The price is speed: their primes have no special form, so reduction is slow, and they are Weierstrass curves without fast complete formulas. They are used mostly by European government systems.

<Quiz id="q1" />

## Curve25519 {#curve25519}

Daniel J. Bernstein published Curve25519 in 2006 with a different philosophy: every parameter must have a public reason, and the reasons must leave no freedom. The curve is the Montgomery curve

$$
\begin{aligned}
v^2 &= u^3 + 486662\,u^2 + u \quad \text{over } \mathbb{F}_p, \\
p &= 2^{255} - 19 ,
\end{aligned}
$$

with base point $u = 9$. Its group has order $8q$ with the prime

$$
\footnotesize
\begin{aligned}
q = {} & 2^{252} \\
& + 27742317777372353535851937790883648493
\end{aligned}
$$

so the cofactor is 8, and rho needs about $\sqrt{q} \approx 2^{126}$ steps, which is counted as the 128-bit level. A stated goal forces each constant.

- **The prime** $2^{255} - 19$ is the largest prime below $2^{255}$ (the program above checks it). Since $2^{255} \equiv 19$, a 510-bit product $h \cdot 2^{255} + \ell$ reduces to $19h + \ell$: one small multiplication and a few additions. A 255-bit number also fits five 51-bit limbs, which suits 64-bit processors.
- **The coefficient** $A = 486662$ is the smallest value with $A - 2$ divisible by 4 (which keeps the ladder's constant $(A-2)/4 = 121665$ small) for which the curve has cofactor exactly 8 and its twist has cofactor 4 and a prime part, the property called twist security in [a later section](#twist).
- **The base point** $u = 9$ is the smallest $u$ that gives a point of order $q$.

Bernstein and Tanja Lange call this property **rigidity**: the design procedure is simple, published and leaves no choices, so there was no room to hide a backdoor. Rigidity concerns the process. It does not make a curve stronger, but it removes the doubt that hangs over the NIST seeds.

## X25519 and clamping {#x25519}

**X25519**, specified with X448 in RFC 7748 (2016), is Diffie-Hellman on Curve25519, in the style introduced with [ElGamal](/elgamal-and-hybrid-encryption). A secret key is 32 random bytes $k$, a public key is the $u$-coordinate of $[k]$ times the base point, and the shared secret is $[k_A]$ applied to Bob's public $u$, which equals $[k_B]$ applied to Alice's. Only $u$-coordinates ever travel, and the [Montgomery ladder](/ecdlp-and-scalar-multiplication) computes $[k]u$ from $u$ alone. The program implements it from the RFC. It is a model for learning; real systems use a vetted library such as libsodium or BoringSSL, whose code is constant time.

```python id="x25519-core"
P, A24 = 2**255 - 19, 121665          # A24 = (486662 - 2) / 4

def clamp(k):                         # clear bits 0, 1, 2 and 255, set bit 254
    k = int.from_bytes(k, "little")
    return (k & ~7 & ~(1 << 255)) | (1 << 254)

def ladder(k, u):                     # returns (X, Z) of [k](u, ...)
    x2, z2, x3, z3 = 1, 0, u, 1
    for t in reversed(range(255)):
        if (k >> t) & 1:
            x2, z2, x3, z3 = x3, z3, x2, z2
        a, b, c, d = x2 + z2, x2 - z2, x3 + z3, x3 - z3
        da, cb, aa, bb = d * a, c * b, a * a, b * b
        x3, z3 = (da + cb) ** 2 % P, u * (da - cb) ** 2 % P
        x2, z2 = aa * bb % P, (aa - bb) * (aa + A24 * (aa - bb)) % P
        if (k >> t) & 1:
            x2, z2, x3, z3 = x3, z3, x2, z2
    return x2, z2

def x25519(k, u):
    x, z = ladder(clamp(k), int.from_bytes(u, "little") % 2**255)
    return (x * pow(z, P - 2, P) % P).to_bytes(32, "little")
```

Run on the key pair of RFC 7748, section 6.1, it reproduces Alice's and Bob's public keys and their shared secret byte for byte (the program prints the first 8 bytes of each and the result of comparing all 32):

```text id="x25519-out"
Alice public: 8520f0098930a754 True
Bob public:   de9edb7d7b7dc1b4 True
shared:       4a5d9d5ba4ce2de1 True True
```

<details><summary>Full program: X25519 with the RFC 7748 test vectors</summary>

```python title="x25519.py"
# X25519 (RFC 7748) with the Montgomery ladder, checked against the RFC's
# test vectors. For learning only: real systems use a vetted library.
P, A24 = 2**255 - 19, 121665          # A24 = (486662 - 2) / 4

def clamp(k):                         # clear bits 0, 1, 2 and 255, set bit 254
    k = int.from_bytes(k, "little")
    return (k & ~7 & ~(1 << 255)) | (1 << 254)

def ladder(k, u):                     # returns (X, Z) of [k](u, ...)
    x2, z2, x3, z3 = 1, 0, u, 1
    for t in reversed(range(255)):
        if (k >> t) & 1:
            x2, z2, x3, z3 = x3, z3, x2, z2
        a, b, c, d = x2 + z2, x2 - z2, x3 + z3, x3 - z3
        da, cb, aa, bb = d * a, c * b, a * a, b * b
        x3, z3 = (da + cb) ** 2 % P, u * (da - cb) ** 2 % P
        x2, z2 = aa * bb % P, (aa - bb) * (aa + A24 * (aa - bb)) % P
        if (k >> t) & 1:
            x2, z2, x3, z3 = x3, z3, x2, z2
    return x2, z2

def x25519(k, u):
    x, z = ladder(clamp(k), int.from_bytes(u, "little") % 2**255)
    return (x * pow(z, P - 2, P) % P).to_bytes(32, "little")

if __name__ == "__main__":
    h, nine = bytes.fromhex, (9).to_bytes(32, "little")
    a = h("77076d0a7318a57d3c16c17251b26645df4c2f87ebc0992ab177fba51db92c2a")
    b = h("5dab087e624a8a4b79e17f8b83800ee66f3bb1292618b6fd1c2f8b27ff88e0eb")
    A, B = x25519(a, nine), x25519(b, nine)
    print("Alice public:", A.hex()[:16], A.hex() == "8520f0098930a754748b7ddcb43ef75a0dbf3a0d26381af4eba4a98eaa9b4e6a")
    print("Bob public:  ", B.hex()[:16], B.hex() == "de9edb7d7b7dc1b4d35b61c2ece435373f8343c85b78674dadfc7e146f882b4f")
    s = x25519(a, B)
    print("shared:      ", s.hex()[:16], s == x25519(b, A),
          s.hex() == "4a5d9d5ba4ce2de1728e3bf480350f25e07e21c947d19e3376f09b3c1e161742")
```

</details>

Before use, the secret bytes are **clamped**: the three lowest bits are cleared, the highest bit (bit 255) is cleared and bit 254 is set.

![Two rows of eight bit cells. The lowest byte k[0] shows bits 7 to 0, with bits 2, 1 and 0 forced to 0 and the rest marked x; a note says the result is divisible by 8. The highest byte k[31] shows bits 255 to 248, with bit 255 forced to 0 and bit 254 forced to 1; a note says every scalar has its top bit in the same place. Cells marked x keep the random bits, and bytes k[1] to k[30] are unchanged.](figures/clamping.svg)

*Figure 2. Clamping fixes five bits of the 256-bit secret and keeps the other 251.*

Each forced bit has a job.

- **A multiple of 8.** An attacker may send, instead of an honest public key, a point $T$ of small order (1, 2, 4 or 8, the orders the cofactor allows). Since $8T$ is the identity, a clamped $k$ sends $T$ to the identity, and the result reveals nothing about $k$ beyond what the attacker already knows. Without clamping, $[k]T$ would reveal $k \bmod 8$.
- **Bit 254 set, bit 255 clear.** Every scalar lies between $2^{254}$ and $2^{255}$, so a ladder that starts at the highest set bit runs the same number of steps for every key, and timing cannot reveal how many leading zeros the key had.

The next program tries the first defence on Curve25519 itself. The $u$-coordinate 1 is on Curve25519 (because $1 + 486662 + 1$ is a square modulo $p$), and the ladder shows that this point has order 4. Any clamped key maps it to the identity, and X25519 then outputs 32 zero bytes. RFC 7748 lets implementations check for that all-zero output, and TLS 1.3 requires the check and aborts the handshake.

```python title="small_order.py"
# Clamping against small-order points on Curve25519. For learning only.
from x25519 import P, clamp, ladder, x25519

q = 2**252 + 27742317777372353535851937790883648493   # the prime subgroup order
print("[q](9) is the identity:", ladder(q, 9)[1] == 0)

print("u = 1 on the curve:", pow(1 + 486662 + 1, (P - 1) // 2, P) == 1)
for k in range(1, 5):
    x, z = ladder(k, 1)
    print(f"[{k}](u=1):", "identity" if z == 0 else f"u = {x * pow(z, P - 2, P) % P}")

key = bytes(range(1, 33))             # any 32-byte secret
print("clamped key mod 8:", clamp(key) % 8)
print("X25519(key, u=1):", x25519(key, (1).to_bytes(32, "little")).hex()[:16], "...")
```

```text output-of="small_order"
[q](9) is the identity: True
u = 1 on the curve: True
[1](u=1): u = 1
[2](u=1): u = 0
[3](u=1): u = 1
[4](u=1): identity
clamped key mod 8: 0
X25519(key, u=1): 0000000000000000 ...
```

The first line confirms the order of the base point. The doubling of $u = 1$ is $u = 0$, the point $(0, 0)$ of order 2, and doubling that gives the identity.

<Quiz id="q2" />

## Curve448 and Elligator {#curve448}

For a higher security level, Mike Hamburg proposed Curve448 in 2015. It is a Montgomery curve over the field with

$$
\begin{aligned}
p &= 2^{448} - 2^{224} - 1 = \varphi^2 - \varphi - 1, \\
\varphi &= 2^{224},
\end{aligned}
$$

a "golden-ratio" prime (the golden ratio is the root of $x^2 - x - 1$), so a 448-bit number splits into two halves and reduction uses only additions of halves. The cofactor is 4 and the security level 224 bits. X448 is its Diffie-Hellman function in TLS 1.3, and Ed448 its signature scheme.

**Elligator** (Bernstein, Hamburg, Krasnova and Lange, 2013) solves a different problem: making a public key look like random bytes. A Curve25519 $u$-coordinate is not uniform, since only about half of all field elements are $u$-coordinates of curve points, so a censor can tell key exchanges apart from random traffic. Elligator 2, which needs a point of order 2 (every Montgomery curve has one), maps field elements onto about half of the curve's points and back. A program that wants a hidden key draws key pairs until the public key has an encoding, which takes two tries on average, and then sends the encoding, which is indistinguishable from a uniform string. Curve25519 supports Elligator 2; the prime-order NIST curves do not.

## Edwards curves and complete addition {#edwards}

The Weierstrass addition law has cases. To add $P$ and $Q$, code must check whether either is the point at infinity, whether $P = -Q$, and whether $P = Q$ (the slope becomes the tangent). Each check is a branch, and branches cause trouble: their timing can depend on secrets, an attacker can steer inputs into a rarely tested case, and implementers forget one.

Harold Edwards described a new normal form for elliptic curves in 2007, and Bernstein and Lange showed in the same year how fast it is for cryptography. On the twisted Edwards curve $ax^2 + y^2 = 1 + dx^2y^2$ the sum of $(x_1, y_1)$ and $(x_2, y_2)$ is

$$
\begin{aligned}
x_3 &= \frac{x_1 y_2 + y_1 x_2}{1 + d x_1 x_2 y_1 y_2}, \\
y_3 &= \frac{y_1 y_2 - a x_1 x_2}{1 - d x_1 x_2 y_1 y_2} .
\end{aligned}
$$

The identity is the ordinary point $(0, 1)$, and the negative of $(x, y)$ is $(-x, y)$. The same formula doubles a point, adds the identity, and adds a point to its negative. When $a$ is a square and $d$ is not a square in $\mathbb{F}_p$, the denominators are never zero, so the formula is **complete**: it works for every pair of points with no special case at all.

The program tests this on the toy curve $x^2 + y^2 = 1 + dx^2y^2$ over $\mathbb{F}_{13}$, once with $d = 2$, which is not a square modulo 13, and once with $d = 3$, which is ($4^2 = 16 \equiv 3$).

```python title="edwards_toy.py"
# The Edwards addition law x^2 + y^2 = 1 + d x^2 y^2 over F_13. For learning only.
p = 13

def points(d):
    return [(x, y) for x in range(p) for y in range(p)
            if (x * x + y * y - 1 - d * x * x * y * y) % p == 0]

def add(P, Q, d):                     # the one formula, no cases
    (x1, y1), (x2, y2) = P, Q
    t = d * x1 * x2 * y1 * y2
    return ((x1 * y2 + y1 * x2) * pow(1 + t, -1, p) % p,
            (y1 * y2 - x1 * x2) * pow(1 - t, -1, p) % p)

for d in (2, 3):
    pts = points(d)
    square = any(s * s % p == d for s in range(p))
    bad = sum(1 for P in pts for Q in pts
              if (1 + d * P[0] * Q[0] * P[1] * Q[1]) % p == 0
              or (1 - d * P[0] * Q[0] * P[1] * Q[1]) % p == 0)
    print(f"d = {d} ({'square' if square else 'non-square'}): {len(pts)} points, "
          f"{bad} of {len(pts) ** 2} pairs divide by zero")

pts = points(2)
print("d = 2 sums stay on the curve:", all(add(P, Q, 2) in pts for P in pts for Q in pts))
print("identity (0, 1):", all(add(P, (0, 1), 2) == P for P in pts),
      " inverse (-x, y):", all(add(P, (-P[0] % p, P[1]), 2) == (0, 1) for P in pts))
```

```text output-of="edwards_toy"
d = 2 (non-square): 8 points, 0 of 64 pairs divide by zero
d = 3 (square): 12 points, 64 of 144 pairs divide by zero
d = 2 sums stay on the curve: True
identity (0, 1): True  inverse (-x, y): True
```

With $d = 2$ all 64 ordered pairs add cleanly, every sum is on the curve, and the identity and negatives behave as stated. With $d = 3$ the formula fails for 64 of the 144 pairs, because the curve then has points "at infinity" that the affine equation cannot represent.

In the extended coordinates of Hisil, Wong, Carter and Dawson (2008), an addition costs 8 field multiplications and a doubling 4 multiplications and 4 squarings, which is among the fastest known for any curve shape.

> [!DEEPER] Going deeper: complete formulas on Weierstrass curves
> Prime-order Weierstrass curves are not stuck with branches. Renes, Costello and Batina (2016) gave complete addition formulas for every prime-order short Weierstrass curve, P-256 included. They cost noticeably more than the Edwards formulas, which is why the practical statement is that Weierstrass curves lack *fast* complete formulas. Libraries that need P-256 for compliance increasingly use these formulas to remove the branches.

<Quiz id="q3" />

## Ed25519: the same group in another shape {#ed25519}

Ed25519, the signature scheme of Bernstein, Duif, Lange, Schwabe and Yang (2012), runs on the twisted Edwards curve

$$
\begin{aligned}
-x^2 + y^2 &= 1 + d x^2 y^2 \quad \text{over } \mathbb{F}_{2^{255}-19}, \\
d &= -\frac{121665}{121666} .
\end{aligned}
$$

Here $a = -1$ is a square modulo $p$ and $d$ is not, so the addition law is complete. The curve is **birationally equivalent** to Curve25519: rational maps in both directions send points to points and sums to sums, with finitely many exceptions such as the identity. They are

$$
\begin{aligned}
(x, y) &= \left(\frac{\sqrt{-486664}\, u}{v},\ \frac{u - 1}{u + 1}\right), \\
(u, v) &= \left(\frac{1 + y}{1 - y},\ \frac{\sqrt{-486664}\,(1 + y)}{(1 - y)\, x}\right).
\end{aligned}
$$

The group is the same; only the coordinates differ. X25519 uses the Montgomery shape, where the $u$-only ladder is simplest, and Ed25519 the Edwards shape, where signatures need full additions. One security analysis covers both. The program maps the Curve25519 base point $u = 9$ and lands exactly on the Ed25519 base point of RFC 8032, whose $y$ is $4/5$.

<details><summary>Program: mapping the Curve25519 base point to Ed25519</summary>

```python title="ed25519_map.py"
# From the Curve25519 base point to the Ed25519 base point (RFC 7748, RFC 8032).
P = 2**255 - 19
inv = lambda z: pow(z, P - 2, P)

def sqrt(a):                          # p = 5 (mod 8)
    r = pow(a, (P + 3) // 8, P)
    return r if (r * r - a) % P == 0 else r * pow(2, (P - 1) // 4, P) % P

u = 9
v = 14781619447589544791020593568409986887264606134616475288964881837755586237401
print("(9, v) on Curve25519:", (v * v - (u**3 + 486662 * u * u + u)) % P == 0)

s = sqrt(-486664 % P)
x, y = s * u * inv(v) % P, (u - 1) * inv(u + 1) % P
x = x if x % 2 == 0 else P - x        # the base point uses the even square root
d = -121665 * inv(121666) % P
print("on -x^2 + y^2 = 1 + d x^2 y^2:", (-x * x + y * y - 1 - d * x * x * y * y) % P == 0)
print("y = 4/5:", y == 4 * inv(5) % P)
print("x matches RFC 8032:", x == 15112221349535400772501151409588531511454012693041857206046113283949847762202)
print("y matches RFC 8032:", y == 46316835694926478169428394003475163141307993866256225615783033603165251855960)
print("d is a non-square:", pow(d, (P - 1) // 2, P) == P - 1)
```

```text output-of="ed25519_map"
(9, v) on Curve25519: True
on -x^2 + y^2 = 1 + d x^2 y^2: True
y = 4/5: True
x matches RFC 8032: True
y matches RFC 8032: True
d is a non-square: True
```

</details>

The $y$ coordinate is $(9 - 1)/(9 + 1) = 4/5$, which is where the constant in RFC 8032 comes from. Ed448, nicknamed "Goldilocks", is the 224-bit companion, specified with Ed25519 in RFC 8032 (2017) and used in TLS 1.3. It sits on an untwisted Edwards curve over the Curve448 prime that is linked to Curve448 by a map of degree 4 (an isogeny) instead of a birational map, but the effect is the same: one group, two convenient shapes.

## The cofactor and Ristretto {#cofactor}

Curve25519 and Ed25519 have $8q$ points, so besides the prime-order subgroup there are 8 points whose order divides 8, the **torsion** points. If $P$ lies in the prime-order subgroup and $T$ is a torsion point, then $P$ and $P + T$ are different curve points with different encodings, yet after multiplying by 8 they agree. A protocol that thinks of keys and signatures as elements of a group of prime order $q$ now has up to eight byte strings for each element. This has caused real bugs. Some Ed25519 verifiers accept signatures that others reject, depending on whether they multiply by the cofactor, and in 2017 the Monero cryptocurrency fixed a flaw where adding a torsion point to a transaction's "key image" let one coin be spent more than once.

The standard repairs are clamping (X25519), multiplying by the cofactor before comparing, and checking $[q]P = \mathcal{O}$ on received points. A cleaner fix changes the group that the protocol sees. Hamburg's **Decaf** (2015) for cofactor-4 curves, extended to cofactor 8 as **Ristretto**, defines an encoding that sends each coset $P + \{\text{torsion}\}$ to exactly one byte string and rejects all others. The protocol then works in a genuine prime-order group, ristretto255, while the arithmetic still uses the fast Edwards formulas. Ristretto255 and decaf448 are specified in RFC 9496 (2023), and ristretto255 is used, for example, in Signal's anonymous group credentials.

## secp256k1 and pairing-friendly curves {#secp256k1}

The curve of Bitcoin and Ethereum comes from the industry standard SEC 2 (2010):

$$
\begin{aligned}
\text{secp256k1}: \ y^2 &= x^3 + 7, \\
p &= 2^{256} - 2^{32} - 977 ,
\end{aligned}
$$

with prime order (cofactor 1). The "k" marks a **Koblitz** curve, one with $a = 0$ and a special structure: since $p \equiv 1 \pmod 3$ there is a cube root of unity $\beta$ in $\mathbb{F}_p$, and the map $(x, y) \mapsto (\beta x, y)$ is a fast way to multiply a point by a fixed scalar $\lambda$. The Gallant-Lambert-Vanstone (GLV) method, met in [the previous chapter](/ecdlp-and-scalar-multiplication#shamir-glv), uses it to split a 256-bit scalar into two half-length ones, which speeds up scalar multiplication. Bitcoin's creator never explained the choice. Plausible reasons are distrust of the NIST seeds, the GLV speed-up, and the fact that the curve was already in SEC 2.

The same structure has a cost. The curve has a tiny "complex multiplication discriminant" ($D = -3$), which the [SafeCurves criteria](#checklist) reject as unnecessary extra structure, and $a = 0$ with prime order rules out the Montgomery and Edwards shapes and some side-channel-resistant formulas.

The most famous secp256k1 incidents have nothing to do with the curve. An ECDSA signature uses a secret per-signature value, the nonce $k$, and two signatures made with the same $k$ give two linear equations in two unknowns, the nonce and the private key, which any attacker can solve. The mistake breaks ECDSA on every curve. RFC 6979 (2013) avoids it by deriving $k$ deterministically from the private key and the message, and the signatures chapters return to it.

> [!DEEPER] Going deeper: pairing-friendly curves
> A **pairing** is a map $e : E_1 \times E_2 \to G_T$ into the multiplicative group of an extension field with $e(aP, bQ) = e(P, Q)^{ab}$. Pairings make possible identity-based encryption, BLS signatures (which many signers can aggregate into one) and the zk-SNARK proof systems. They need curves with a small *embedding degree* $k$, the smallest $k$ with $q \mid p^k - 1$. For an ordinary curve $k$ is enormous, which matters: the [MOV attack](/ecdlp-and-scalar-multiplication#weak-curves) uses the pairing to move an elliptic-curve discrete logarithm into $\mathbb{F}_{p^k}^*$, where sub-exponential algorithms apply, and a small $k$ makes that move cheap. Pairing-friendly curves such as BN254 and BLS12-381 (both with $k = 12$) are chosen so that the field $\mathbb{F}_{p^{12}}$ is still large enough. BLS12-381 carries the aggregate signatures of Ethereum's proof-of-stake chain. Such curves are deliberate exceptions to the checklist that follows.

## Twists and invalid points {#twist}

Every curve $E: y^2 = x^3 + ax + b$ has a partner. Pick a non-square $c$ in $\mathbb{F}_p$; the **quadratic twist** is

$$
E' : \ y^2 = x^3 + ac^2x + bc^3 .
$$

For each $x$, the right-hand side $x^3 + ax + b$ is a nonzero square, a non-square, or zero. A nonzero square gives two points on $E$. A non-square gives none on $E$, but then $c$ times it is a square, and the twist has two points at the matching $x$-coordinate ($cx$, after rescaling). Zero gives one point on each. Counting the two points at infinity,

$$
\#E + \#E' = 2p + 2 .
$$

![A table for x from 0 to 12 over the field with 13 elements, with rows for x, the value of x cubed plus x plus 1, the points of E with that x, and the points of the twist E prime with that x. Nonzero squares give two points on E, non-squares two points on E prime, and at x equal to 7 the value is zero and each curve has one point. E has 1 plus 16 plus 1 equals 18 points, E prime has 1 plus 8 plus 1 equals 10, and 18 plus 10 is 28, which is 2 times 13 plus 2.](figures/twist-count.svg)

*Figure 3. Every x lands on the curve or on its twist, so the two counts add up to 2p + 2.*

**Why twists matter.** An $x$-only ladder never looks at $y$, and on many curves it never uses $b$ either. If an implementation receives an $x$-coordinate and does not check it, an $x$ whose right-hand side is a non-square is a point on the twist, and the ladder happily computes $[k]$ times it there. If $\#E'$ has small factors, the attacker picks a point of small order $r$ on the twist, learns $k \bmod r$ from the result, repeats with other small orders, and combines the remainders with the Chinese remainder theorem, as in [Pohlig-Hellman](/ecdlp-and-scalar-multiplication). This is the **invalid-curve attack** in its $x$-only form; on Weierstrass curves with full coordinates the attacker can even pick points on curves with any other $b$, because the addition formulas never use $b$.

A curve is **twist secure** when $\#E'$ also has a large prime factor, so a point on the twist leaks nothing useful even if validation is skipped. The program counts both curves for the toy of Figure 3 and for two curves over $\mathbb{F}_{101}$, then checks Curve25519.

<details><summary>Program: counting points on curves and their twists</summary>

```python title="twist.py"
# A curve and its quadratic twist: #E + #E' = 2p + 2. For learning only.
from primes import is_prime

def count(p, a, b):                   # points of y^2 = x^3 + ax + b, with infinity
    n = 1
    for x in range(p):
        r = (x**3 + a * x + b) % p
        n += 1 if r == 0 else (2 if pow(r, (p - 1) // 2, p) == 1 else 0)
    return n

def factor(n):
    f, k = [], 2
    while n > 1:
        while n % k == 0:
            f, n = f + [k], n // k
        k += 1
    return f

c = 2                                 # 2 is not a square mod 13 or mod 101
for p, a, b in ((13, 1, 1), (101, 8, 12), (101, 3, 17)):
    e, t = count(p, a, b), count(p, a * c * c, b * c**3)
    print(f"p={p}, a={a}, b={b}: #E = {e} {factor(e)}, #E' = {t} {factor(t)}, sum {e + t}")

p, q = 2**255 - 19, 2**252 + 27742317777372353535851937790883648493
twist = 2 * p + 2 - 8 * q
print(f"Curve25519: #E = 8q, #E' = 4q' with q' prime: {twist % 4 == 0 and is_prime(twist // 4)}")
print(f"q has {q.bit_length()} bits, q' has {(twist // 4).bit_length()} bits")
```

</details>

```text output-of="twist"
p=13, a=1, b=1: #E = 18 [2, 3, 3], #E' = 10 [2, 5], sum 28
p=101, a=8, b=12: #E = 113 [113], #E' = 91 [7, 13], sum 204
p=101, a=3, b=17: #E = 107 [107], #E' = 97 [97], sum 204
Curve25519: #E = 8q, #E' = 4q' with q' prime: True
q has 253 bits, q' has 253 bits
```

Both curves over $\mathbb{F}_{101}$ have prime order, so the curve itself has nothing small to exploit. The first has a twist of order $91 = 7 \cdot 13$: points of order 7 and 13 on the twist give away $k \bmod 7$ and $k \bmod 13$ up to sign, and so all but a few candidates for $k$, from two unvalidated exchanges. The second has a twist of prime order 97 and is twist secure. Curve25519 was chosen so that its twist has order $4q'$ with $q'$ a 253-bit prime, which is exactly what the choice of $A = 486662$ guaranteed.

<Quiz id="q4" />

## The SafeCurves checklist and the major curves compared {#checklist}

The [previous chapter](/ecdlp-and-scalar-multiplication#weak-curves) derived four classical checks; with twist security added, a curve for discrete-logarithm cryptography should pass these:

1. **Order.** $\#E = hq$, where $q$ is a big prime and the cofactor $h$ is tiny (1, 4 or 8), so Pohlig-Hellman has nothing to split.
2. **Large embedding degree**, so the MOV pairing attack does not apply.
3. **Not anomalous**: $\#E \ne p$, since Smart's attack solves the discrete logarithm on such curves in polynomial time.
4. **Twist security**, so missing validation does not leak the key.
5. **A large CM discriminant** $|D|$, avoiding extra structure that might help an attacker.

Bernstein and Lange's **SafeCurves** project adds criteria about trust and implementation: rigidity, complete addition formulas, a Montgomery ladder, and indistinguishability from random strings through Elligator. Curve25519 and Ed448 meet every criterion. The NIST curves fail, among others, the rigidity and completeness criteria. Five common curves compare as follows.

| Curve | Shape | Cofactor | Security |
|---|---|---|---|
| Curve25519 | Montgomery | 8 | 128 bits |
| Ed25519 | twisted Edwards | 8 | 128 bits |
| Ed448 | Edwards | 4 | 224 bits |
| P-256 | Weierstrass | 1 | 128 bits |
| secp256k1 | Weierstrass | 1 | 128 bits |

Their other properties differ as follows.

- *Fast complete formulas* in the shape used: Ed25519 and Ed448.
- *Rigid parameters*: Curve25519, Ed25519 and Ed448; secp256k1 partly; P-256 not.
- *Elligator encoding*: Curve25519, Ed25519 and Ed448.
- *GLV speed-up*: secp256k1 alone.
- *Used with an $x$-only ladder*: Curve25519 (X25519).
- *Twist secure*: all five.

The recommendations follow. For key exchange in a new design use X25519, or X448 for a higher margin; for signatures use Ed25519 or Ed448. Use P-256 where compliance demands it; it is sound and now often implemented with complete formulas, and NIST itself added Curve25519, Curve448 and their Edwards forms to its list of approved curves in SP 800-186 (2023). secp256k1 is entrenched in blockchains but has no advantage for a new protocol.

<Quiz id="q5" />

## Equal security across families {#key-sizes}

Key sizes cannot be compared across families directly: a 256-bit AES key, a 256-bit curve and a 256-bit RSA modulus offer very different protection. The common currency is the **security level**: a scheme has $s$-bit security when the best known attack needs about $2^s$ operations. NIST SP 800-57 and the German BSI guideline TR-02102-1 agree on the following equivalences.

| Security level (bits) | Curve group order (bits) | RSA or DH modulus (bits) | Modulus / order |
|---|---|---|---|
| 80 | 160 | 1024 | 6.4 |
| 112 | 224 | 2048 | 9.1 |
| 128 | 256 | 3072 | 12 |
| 192 | 384 | 7680 | 20 |
| 256 | 512 | 15360 | 30 |

A symmetric key needs exactly as many bits as the level: AES-128 for 128 bits, AES-256 for 256.

The curve column is simply twice the security level, because Pollard's rho on a group of order about $2^{m}$ takes about $2^{m/2}$ steps. Doubling the security level doubles the curve size. The RSA column grows much faster, because the number field sieve that factors a modulus $N$ runs in sub-exponential time, roughly

$$
\exp\!\left(1.923\,(\ln N)^{1/3} (\ln \ln N)^{2/3}\right).
$$

Doubling the security from 128 to 256 bits multiplies the RSA modulus by 5. The program evaluates NIST's own estimate of the sieve's work for each modulus and the size ratios.

<details><summary>Program: the key-size table and the sieve estimate</summary>

```python title="keysizes.py"
# Equal-security key sizes, the factoring estimate behind the RSA column,
# and the sizes on the wire at the 128-bit level.
import math

def nfs_bits(n):                      # NIST's estimate of the work to factor an n-bit modulus
    x = n * math.log(2)
    return (1.923 * x ** (1 / 3) * math.log(x) ** (2 / 3) - 4.69) / math.log(2)

TABLE = [(80, 1024, 160), (112, 2048, 224), (128, 3072, 256), (192, 7680, 384), (256, 15360, 512)]
print("level  RSA/DH  NFS work  ECC  ECC/2  ratio")
for level, rsa, ecc in TABLE:
    print(f"{level:5}  {rsa:6}  {nfs_bits(rsa):8.1f}  {ecc:3}  {ecc // 2:5}  {rsa / ecc:5.1f}")

print("RSA-3072 modulus:", 3072 // 8, "bytes; P-256 point:", 1 + 32, "compressed,",
      1 + 2 * 32, "uncompressed; X25519 key:", (255 + 7) // 8, "bytes")
```

```text output-of="keysizes"
level  RSA/DH  NFS work  ECC  ECC/2  ratio
   80    1024      80.0  160     80    6.4
  112    2048     110.1  224    112    9.1
  128    3072     132.0  256    128   12.0
  192    7680     196.3  384    192   20.0
  256   15360     262.6  512    256   30.0
RSA-3072 modulus: 384 bytes; P-256 point: 33 compressed, 65 uncompressed; X25519 key: 32 bytes
```

</details>

The sieve estimate lands within a few bits of each level, which is how the table was made, and the last column shows the gap widening from the 80-bit level to the 256-bit level.

![A plot of key size in bits on a logarithmic axis from 64 to 16384 against security level at 80, 112, 128, 192 and 256 bits. The symmetric-key line is lowest and equals the security level. The elliptic-curve line is twice the level, from 160 to 512, parallel to the symmetric line. The RSA and DH line starts at 1024 and bends upward to 15360, moving away from the other two.](figures/key-sizes.svg)

*Figure 4. On a log scale, curve sizes run parallel to symmetric keys while RSA sizes bend away.*

<Quiz id="q6" />

## Key sizes over time and the quantum threat {#quantum}

A key must stay secure for as long as the data it protects matters. NIST SP 800-57 Part 1 accepts the 112-bit level (RSA-2048, a 224-bit curve) through 2030 and asks for 128 bits (RSA-3072, P-256 or Curve25519) beyond it. Data that must stay secret for decades is commonly protected at 192 or 256 bits, with P-384 or P-521.

A large quantum computer would change this for public keys.

- **Shor's algorithm** factors integers and computes discrete logarithms, on curves as well, in polynomial time; for a curve group of order $q$ the cost grows like $(\log q)^3$. Every RSA, Diffie-Hellman and elliptic-curve key size in the table falls, and doubling the curve size buys almost nothing.
- **Grover's algorithm** speeds up brute-force key search only quadratically, so a $k$-bit symmetric key keeps about $k/2$ bits: AES-128 drops to about 64 bits against a quantum attacker and AES-256 keeps about 128.

No such machine exists today, but an adversary can **harvest now and decrypt later**: record encrypted traffic now and break the key exchange once a quantum computer exists. For data that must stay confidential for years the threat is already present, and NIST advises starting the migration now. Its post-quantum standards rely on lattices (ML-KEM and ML-DSA), with hash-based signatures as a conservative alternative; codes are a further option, and isogeny-based schemes, also built on elliptic curves, were a candidate until the SIKE scheme was broken by a classical attack. Deployments currently combine both worlds in **hybrid** key exchange, for example X25519 together with ML-KEM, and the session key stays safe as long as one of the two holds.

<Quiz id="q7" />

## Why curves win in practice, and where RSA still does {#practice}

At the 128-bit level the size difference is visible everywhere.

| At 128-bit security | RSA-3072 | P-256 | X25519 or Ed25519 |
|---|---|---|---|
| Public key | 384 bytes | 33 bytes compressed, 65 uncompressed | 32 bytes |
| Signature | 384 bytes | 64 bytes | 64 bytes |
| Key generation | find two 1536-bit primes | one random scalar, one scalar multiplication | the same |

**Speed.** An RSA-3072 private-key operation takes a few milliseconds on a laptop core and a P-256 or Ed25519 signature a few tens of microseconds. Key generation differs even more. By the prime number theorem, about one in $\ln 2^{1536} \approx 1065$ numbers near $2^{1536}$ is prime, so finding one prime takes about 532 odd candidates and their Miller-Rabin tests, and RSA needs two. A curve key is a random 256-bit integer and one scalar multiplication, which even a small microcontroller finishes in well under a second.

**Where RSA wins.** Verification with $e = 65537 = 2^{16} + 1$ is 16 squarings and 1 multiplication, 17 modular multiplications in all, while a 3072-bit private exponent needs about 3072 squarings and 1536 multiplications, about 4608. ECDSA verification needs two full scalar multiplications. RSA verification is therefore as fast as ECDSA verification or faster, and curves win most clearly when the *signer* is the constrained party, such as a smart card or a sensor.

**Bandwidth and devices.** In a TLS 1.3 handshake an X25519 key share is 32 bytes, compared with 384 bytes or more for RSA key transport, which TLS 1.3 removed. Smaller keys shrink X.509 certificates and handshakes, which helps phones on slow links, and 256-bit curve arithmetic runs on 8-bit microcontrollers that have only a few kilobytes of memory, using far less energy than RSA at the same level.

**Adoption.** TLS 1.3 (2018) requires ephemeral Diffie-Hellman, usually X25519 or P-256, in every full handshake. OpenSSH defaults to Ed25519 keys, WireGuard is built on Curve25519, Signal and WhatsApp use X25519 (iMessage uses P-256), DNSSEC is moving to ECDSA and Ed25519, minisign and signify sign code with Ed25519, and Bitcoin and Ethereum use secp256k1.

## How elliptic-curve deployments fail {#failures}

The mathematics of good curves has held up; the failures came from implementations.

- **A repeated nonce.** In 2010 the fail0verflow group showed that Sony's PlayStation 3 signed its firmware with ECDSA using the same nonce every time; two signatures gave away Sony's private signing key.
- **Missing point validation.** In 2015 Jager, Schwenk and Somorovsky showed that some Java TLS libraries accepted elliptic-curve points without checking the curve equation. By sending points of small order on other curves and combining the leaked remainders with the Chinese remainder theorem, an attacker recovered the server's private key.
- **Timing leaks.** Brumley and Tuveri (2011) recovered an OpenSSL ECDSA key from the timing of thousands of signatures, because the ladder's running time revealed the bit length of each nonce. The Minerva attacks (2019) found the same kind of leak in smart cards and several libraries; a lattice computation turned leaked nonce lengths from many signatures into the key.

Each failure has a standard defence, and good libraries apply them all.

1. **Validate received points**: the coordinates are in range, the point satisfies the curve equation and is not the identity, and on a cofactor curve either $[q]P = \mathcal{O}$ is checked or the result is multiplied by the cofactor.
2. **Run in constant time**: no branches or memory accesses that depend on secrets (the ladder, complete formulas).
3. **Clamp** X25519 scalars and reject an all-zero shared secret.
4. **Derive nonces deterministically** (RFC 6979, or EdDSA's built-in derivation).
5. **Erase secrets** from memory after use.

Hardware attacks add faults and power analysis to this list; the hardware-security chapter on [fault attacks on RSA and ECC](/fault-attacks-on-rsa-and-ecc) covers them. The working rule is to use an audited library (libsodium, BoringSSL, or Python's `cryptography` package) and to write your own elliptic-curve code only to learn.

<Quiz id="q8" />

## A last exercise: an unvalidated toy server {#exercise}

A server uses the curve $y^2 = x^3 + 8x + 12$ over $\mathbb{F}_{101}$, which has prime order 113, with a fixed secret $k$. It runs an $x$-only ladder on any $x$-coordinate it receives and returns the result, without checking that the point is on the curve. How much does an attacker learn about $k$, and what would have stopped the attack?

> [!SOLUTION] Show solution
> 1. The twist has $2 \cdot 101 + 2 - 113 = 91$ points, and $91 = 7 \cdot 13$.
> 2. The attacker sends the $x$-coordinate of a twist point of order 7. The server computes $[k]$ of it on the twist, and the answer is one of 7 points, which reveals $k \bmod 7$ (up to sign, since an $x$-coordinate does not distinguish $R$ from $-R$).
> 3. A point of order 13 reveals $k \bmod 13$ up to sign in the same way, and the Chinese remainder theorem combines each pair of remainders into a value of $k \bmod 91$.
> 4. With the two sign ambiguities that gives 4 residues modulo 91. The curve group has order 113, so $k$ lies between 1 and 112, and each residue matches at most 2 values in that range: at most 8 candidates remain, which the attacker tests directly.
> 5. Checking that the right-hand side $x^3 + 8x + 12$ is a square before using $x$ stops the attack, and so would a twist-secure curve, where every twist point either has large order or is useless.

The [next chapter](/digital-signatures-and-rsa-signatures) turns from key exchange to signatures, starting with what a signature must guarantee and how RSA provides it.
