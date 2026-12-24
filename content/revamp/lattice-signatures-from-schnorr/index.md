---
title: "Lattice Signatures: From Schnorr to Fiat-Shamir with Aborts"
slug: "lattice-signatures-from-schnorr"
date: "2026-12-24"
updated: "2026-12-24"
description: "Why a signature scheme is harder to build from lattices than an encryption scheme, how GGH and NTRUSign gave away their secret bases, and how Schnorr's protocol moved onto a lattice and was made safe by rejection sampling, the idea at the heart of ML-DSA."
tags: [quantum-computing, post-quantum, lattice-signatures, ggh, ntrusign, schnorr, fiat-shamir, rejection-sampling, ml-dsa]
series: "quantum-computing"
series_order: 35
teaches: [qc-signature-leakage, qc-ggh-and-ntrusign, qc-learning-a-parallelepiped, qc-lattice-schnorr, qc-fiat-shamir-with-aborts, qc-rejection-sampling]
mentions: [euf-cma, schnorr-identification, fiat-shamir-transform, honest-verifier-zero-knowledge, nonce-reuse, module-lwe, module-sis, ml-dsa, fn-dsa, babai-rounding]
prerequisites: [ml-kem-fo-transform-and-hybrids, from-regev-to-ml-kem, learning-with-errors, lattices]
merged_from: []
---

With ML-KEM, two machines can settle on a shared key that stays safe even against a quantum attacker. What ML-KEM cannot do is tell either side who is at the other end. If a client runs ML-KEM with an attacker who sits in the middle of the connection, the client ends up sharing a perfectly good key with the attacker. Authentication comes from signatures: the server signs the handshake, and a chain of further signatures from trusted authorities vouches for the server's public key. The RSA, ECDSA and Ed25519 signatures used for this today all fall to Shor's algorithm, so they need lattice replacements too.

Building those replacements took more than a decade of failures. This chapter explains why signing is the harder problem, takes apart the first lattice signatures and the statistical attack that broke them, and then follows the path that worked: start from Schnorr's signature, move it onto a lattice, watch it leak, and repair it by throwing away the signatures that would leak. The repaired scheme, called Fiat-Shamir with aborts, is the core of ML-DSA, which the [next chapter](/ml-dsa-and-falcon) builds in full.

The programs in this chapter are small models written for learning. Real systems use a vetted signature library.

**Prerequisites:** [Lattices and basis reduction](/lattices) for bases, Babai rounding and the closest vector problem; [Learning with errors](/learning-with-errors) and [From Regev to ML-KEM](/from-regev-to-ml-kem) for Module-LWE and the ring $R_q$; [digital signatures](/digital-signatures-and-rsa-signatures), [unforgeability](/indistinguishability-and-unforgeability) and [Schnorr signatures](/schnorr-dsa-and-ecdsa) from the cryptography series.

## What a signature must not give away {#signing-is-harder}

A signature scheme has three algorithms. KeyGen produces a key pair $(pk, sk)$. $\mathrm{Sign}(sk, M)$ produces a signature $\sigma$ on a message $M$. $\mathrm{Verify}(pk, M, \sigma)$ answers accept or reject. Two properties define a good scheme.

> [!DEFINITION] Correctness and EUF-CMA
> **Correctness:** every honestly produced signature verifies, $\mathrm{Verify}(pk, M, \mathrm{Sign}(sk, M)) = \text{accept}$.
>
> **Existential unforgeability under chosen-message attack (EUF-CMA):** an adversary who knows $pk$ and may ask a signing oracle for signatures on any messages it likes cannot produce a valid signature on any message it did not ask about, except with negligible probability.

The signing oracle in that definition is what makes signatures hard. Compare encryption. Anyone can compute a ciphertext from the public key; the secret key is used only to decrypt, and the plaintext it produces stays with its owner. A signer, by contrast, publishes values that are computed from the secret key, possibly millions of them over the key's lifetime, and gives them to anyone who asks. No single signature, and no collection of signatures, may reveal the key.

Schemes built on discrete logarithms solved this problem with little effort. The public key $g^x$ hides $x$, and a signer can add a fresh random number to anything that depends on $x$ before publishing it. Because the group has no edges, the random number spreads the result uniformly over the whole group, and nothing about $x$ shows.

Lattices behave differently. A lattice secret is a vector or polynomial with *small* coefficients, and the operations are linear. A signature computed from a small secret by a linear map is itself a small linear combination of the secret, and such values have a statistical shape: they lie in a particular region, cluster in particular directions, or stop at particular edges. An attacker with enough signatures can measure that shape. The earliest lattice signature schemes ran quickly and used compact keys, and measurements of this kind broke them.

Two designs survived. NIST selected both in 2022 for standardisation:

- **ML-DSA**, the Module-Lattice-Based Digital Signature Algorithm, standardised as FIPS 204 in August 2024 and known during the competition as CRYSTALS-Dilithium. It follows the **Fiat-Shamir with aborts** paradigm: a Schnorr-like scheme whose signer sometimes discards its work and starts again. This chapter builds its core idea.
- **FN-DSA**, formerly Falcon (the name abbreviates FFT over NTRU-lattice DSA), which will be FIPS 206; as of December 2026 that standard has not been published. It follows the **hash-and-sign** paradigm with a lattice trapdoor, the same plan as the first broken schemes but carried out with Gaussian sampling. The next chapter covers it.

<Quiz id="q1" />

## GGH and NTRUSign: a trapdoor that leaked {#ggh}

The first idea copies RSA signatures. RSA signs by applying a trapdoor function that only the key owner can invert. A lattice offers a natural trapdoor in its bases: every lattice has many bases, and some are much better than others. A **good basis** has short, nearly orthogonal vectors. A **bad basis** spans the same lattice with long, nearly parallel vectors. With a good basis it is easy to find a lattice point close to any target; with a bad one, the same task is an instance of the closest vector problem, which is hard in high dimensions. So the signer keeps a good basis $B_{\mathrm{sec}}$ and publishes a bad one $B_{\mathrm{pub}}$.

The scheme of Goldreich, Goldwasser and Halevi (GGH, 1997) and its faster successor NTRUSign (Hoffstein and coauthors, 2003) sign like this:

1. Hash the message to a target point $m = \mathrm{Hash}(M) \in \mathbb{R}^n$.
2. Find a nearby lattice point with Babai rounding in the secret basis:

$$
s = B_{\mathrm{sec}} \left\lfloor B_{\mathrm{sec}}^{-1} m \right\rceil .
$$

3. The signature is $s$. The verifier checks with the public basis that $s$ is a lattice point (its coordinates in $B_{\mathrm{pub}}$ are integers) and that $\lVert s - m \rVert$ is small.

A forger who holds only the bad basis has to solve a closest vector problem. That looked hard, and the schemes were fast with small keys, so they attracted a lot of attention. Both were broken completely.

**A small example.** Take the secret basis $b_1 = (4, 1)$ and $b_2 = (-1, 3)$, the columns of $B_{\mathrm{sec}}$, whose determinant is 13. The public basis $c_1 = 3b_1 + b_2 = (11, 6)$ and $c_2 = 2b_1 + b_2 = (7, 5)$ generates the same lattice, because the change of basis has determinant 1. For the target $m = (2.8, 6.5)$,

$$
B_{\mathrm{sec}}^{-1} m = \tfrac{1}{13}(14.9,\ 23.2) \approx (1.15,\ 1.78),
$$

which rounds to $(1, 2)$, so $s = b_1 + 2b_2 = (2, 7)$. The verifier finds $s = -3c_1 + 5c_2$, with integer coordinates, and $\lVert s - m \rVert = \lVert (0.8, -0.5) \rVert \approx 0.94$, which is small. The signature is valid.

**Where the error lives.** Write $m = B_{\mathrm{sec}}\, x$ and split the coordinates into their rounded part and a remainder, $x = \lfloor x \rceil + f$ with every coordinate of $f$ in $[-1/2, 1/2)$. Then $s = B_{\mathrm{sec}} \lfloor x \rceil$, and

$$
e = m - s = B_{\mathrm{sec}}\, f .
$$

> [!DEFINITION] Fundamental parallelepiped
> For a basis $B$, $\mathcal{P}(B) = \{ B f : f \in [-1/2, 1/2)^n \}$ is the parallelepiped spanned by the basis vectors and centred at the origin. In two dimensions it is a parallelogram.

Every error $e$ lies in $\mathcal{P}(B_{\mathrm{sec}})$. If the hash outputs behave like uniform random points, $f$ is uniform on the cube and $e$ is uniform on the parallelepiped. Each signature therefore hands the attacker one random point of a region whose shape is the secret basis. In the example, $e = (0.8, -0.5)$ is one such point.

![A two-dimensional lattice of grey dots. From the origin, two short blue arrows b1 and b2 form the secret basis and two long amber arrows c1 and c2, nearly parallel, form the public basis of the same lattice. Around one lattice point, a dashed red parallelogram spanned by b1 and b2 is filled with small red dots, the errors of many signatures, which trace out the parallelogram.](figures/ggh-parallelepiped.svg)

*Figure 1. Each GGH signature gives one random point of the secret parallelepiped. Enough of them draw its outline, which is the secret basis.*

**The second moment.** A number uniform on an interval of length 1 has variance $\int_{-1/2}^{1/2} t^2 \, dt = 1/12$, and the coordinates of $f$ are independent, so $\mathbb{E}[f f^{T}] = \tfrac{1}{12} I$. Averaging $e e^{T}$ over many signatures therefore gives

$$
\begin{aligned}
\mathbb{E}[e e^{T}] &= B_{\mathrm{sec}}\, \mathbb{E}[f f^{T}]\, B_{\mathrm{sec}}^{T}\\
&= \tfrac{1}{12} C, \qquad C = B_{\mathrm{sec}} B_{\mathrm{sec}}^{T}.
\end{aligned}
$$

For the example basis $C$ has rows $(17, 1)$ and $(1, 10)$. The Gram matrix $C$ is a lot of information, but it does not pin down the basis: for any orthogonal matrix $O$, the rotated basis $B_{\mathrm{sec}} O$ has the same Gram matrix, because $O O^{T} = I$. The second moment gives the shape of the parallelepiped up to an unknown rotation.

**The fourth moment.** Nguyen and Regev (2006) removed the rotation. Multiplying each error by $C^{-1/2}$ gives $C^{-1/2} B_{\mathrm{sec}} f = O f$, where $O = C^{-1/2} B_{\mathrm{sec}}$ is orthogonal: the whitened errors fill a cube, turned by the unknown $O$. Along a unit direction $w$ the fourth moment $\mathbb{E}[(w \cdot O f)^4]$ is smallest when $w$ points along an edge of the cube, so a gradient descent over the sphere finds the columns of $O$, and multiplying them by $C^{1/2}$ gives back the secret basis vectors. A few hundred signatures were enough to recover an original NTRUSign key. Countermeasures that added perturbations to the signatures raised the number of signatures needed to several thousand, and Ducas and Nguyen broke those as well in 2012.

> [!DEEPER] Going deeper: why the edges minimise the fourth moment
> Let $f$ have independent coordinates uniform on $[-1/2, 1/2)$, so $\mathbb{E}[f_i^2] = 1/12$ and $\mathbb{E}[f_i^4] = 1/80$. For a unit vector $u$, expanding $(u \cdot f)^4$ and keeping the terms with even powers gives
>
> $$
> \begin{aligned}
> \mathbb{E}[(u \cdot f)^4] &= \tfrac{1}{80} \textstyle\sum_i u_i^4 + \tfrac{3}{144} \big(1 - \sum_i u_i^4\big) \\
> &= \tfrac{1}{48} - \tfrac{1}{120} \textstyle\sum_i u_i^4 .
> \end{aligned}
> $$
>
> On the unit sphere $\sum_i u_i^4$ is largest, equal to 1, exactly at the axis directions $\pm e_i$, where the moment is $1/80$; along a diagonal of a square it is $1/2$ and the moment is $1/60$. Because $w \cdot O f = (O^{T} w) \cdot f$, the minima over $w$ sit at the columns of $O$. The real attack replaces the expectation with an average over the signatures and runs a gradient descent in $n$ dimensions.

The program below runs the whole attack on the example lattice. It signs 1000 random targets with the secret basis, then works only from the messages and signatures: it estimates $C$ from the second moment, whitens, scans the directions of the plane for minima of the fourth moment, and maps them back.

```python id="ggh-attack"
# --- the attack: it sees only messages and signatures
E = [(m[0] - s[0], m[1] - s[1]) for m, s in zip(msgs, sigs)]
C = [[12 * sum(e[i] * e[j] for e in E) / N for j in range(2)] for i in range(2)]
BBT = [[sum(B[i][k] * B[j][k] for k in range(2)) for j in range(2)] for i in range(2)]
print("12 x second moment:", [[round(v, 1) for v in row] for row in C])
print("secret B B^T:      ", BBT)
R = sqrtm(C)
V = [solve(R, e) for e in E]     # whitened errors fill a rotated square


def mom4(deg):
    u = (math.cos(math.radians(deg)), math.sin(math.radians(deg)))
    return sum((v[0] * u[0] + v[1] * u[1]) ** 4 for v in V) / N


lows = [d / 2 for d in range(360) if mom4(d / 2) < min(mom4(d / 2 - 0.5), mom4(d / 2 + 0.5))]
found = [mul(R, (math.cos(math.radians(d)), math.sin(math.radians(d)))) for d in lows]
found = [tuple(round(a) for a in b) for b in found]
print("fourth-moment minima at", lows, "degrees, giving", found)
cols = {(B[0][j] * sgn, B[1][j] * sgn) for j in range(2) for sgn in (1, -1)}
print("secret basis vectors recovered up to sign:", len(set(found)) == 2 and set(found) <= cols)
```

<details><summary>Full program: GGH signing and the parallelepiped attack</summary>

```python title="ggh_leak.py"
# GGH-style signing in two dimensions, and how its signatures give away the secret basis.
# A toy for learning; real systems use a vetted signature library.
import math
import random

B = ((4, -1), (1, 3))            # secret basis, as columns: b1 = (4, 1), b2 = (-1, 3)
U = ((3, 2), (1, 1))             # unimodular (det 1), so P = B U spans the same lattice
P = tuple(tuple(sum(B[i][k] * U[k][j] for k in range(2)) for j in range(2)) for i in range(2))


def mul(M, v):
    return (M[0][0] * v[0] + M[0][1] * v[1], M[1][0] * v[0] + M[1][1] * v[1])


def solve(M, v):                 # M^-1 v for a 2 x 2 matrix
    d = M[0][0] * M[1][1] - M[0][1] * M[1][0]
    return ((M[1][1] * v[0] - M[0][1] * v[1]) / d, (M[0][0] * v[1] - M[1][0] * v[0]) / d)


def sign(m):                     # Babai rounding with the secret basis
    return mul(B, [round(a) for a in solve(B, m)])


def verify(m, s):                # public basis only: s in the lattice and close to m
    a = solve(P, s)
    in_lattice = all(abs(t - round(t)) < 1e-9 for t in a)
    return in_lattice and math.dist(m, s) <= 4     # 4 is a public bound on the error


def sqrtm(C):                    # square root of a symmetric positive 2 x 2 matrix
    r = math.sqrt(C[0][0] * C[1][1] - C[0][1] ** 2)
    t = math.sqrt(C[0][0] + C[1][1] + 2 * r)
    return ((C[0][0] + r) / t, C[0][1] / t), (C[1][0] / t, (C[1][1] + r) / t)


rng = random.Random(2026)
N = 1000
msgs = [(rng.uniform(0, 100), rng.uniform(0, 100)) for _ in range(N)]   # hashed messages
sigs = [sign(m) for m in msgs]
print("public basis:", [P[0][0], P[1][0]], [P[0][1], P[1][1]],
      " all", N, "signatures verify:", all(verify(m, s) for m, s in zip(msgs, sigs)))

# --- the attack: it sees only messages and signatures
E = [(m[0] - s[0], m[1] - s[1]) for m, s in zip(msgs, sigs)]
C = [[12 * sum(e[i] * e[j] for e in E) / N for j in range(2)] for i in range(2)]
BBT = [[sum(B[i][k] * B[j][k] for k in range(2)) for j in range(2)] for i in range(2)]
print("12 x second moment:", [[round(v, 1) for v in row] for row in C])
print("secret B B^T:      ", BBT)
R = sqrtm(C)
V = [solve(R, e) for e in E]     # whitened errors fill a rotated square


def mom4(deg):
    u = (math.cos(math.radians(deg)), math.sin(math.radians(deg)))
    return sum((v[0] * u[0] + v[1] * u[1]) ** 4 for v in V) / N


lows = [d / 2 for d in range(360) if mom4(d / 2) < min(mom4(d / 2 - 0.5), mom4(d / 2 + 0.5))]
found = [mul(R, (math.cos(math.radians(d)), math.sin(math.radians(d)))) for d in lows]
found = [tuple(round(a) for a in b) for b in found]
print("fourth-moment minima at", lows, "degrees, giving", found)
cols = {(B[0][j] * sgn, B[1][j] * sgn) for j in range(2) for sgn in (1, -1)}
print("secret basis vectors recovered up to sign:", len(set(found)) == 2 and set(found) <= cols)
```

</details>

```text output-of="ggh_leak"
public basis: [11, 6] [7, 5]  all 1000 signatures verify: True
12 x second moment: [[17.5, 0.9], [0.9, 10.5]]
secret B B^T:       [[17, 1], [1, 10]]
fourth-moment minima at [17.0, 106.5] degrees, giving [(4, 1), (-1, 3)]
secret basis vectors recovered up to sign: True
```

Every signature verified, and the estimated Gram matrix is within sampling error of the true one. The two minima of the fourth moment, almost a right angle apart as the axes of a square must be, map back to exactly $b_1$ and $b_2$ after rounding.

The lesson reaches beyond GGH. A forger who holds only the public basis still faces a hard closest vector problem. The leak came from the shape of the signer's own errors. A safe lattice signature must produce signatures whose distribution can be described without mentioning the secret. ML-DSA achieves this by rejection, as the rest of this chapter shows. FN-DSA keeps hash-and-sign but replaces Babai rounding with sampling from a wide discrete Gaussian, whose output does not depend on which good basis produced it.

<Quiz id="q2" />

<Quiz id="q3" />

## Schnorr's protocol, with small numbers {#schnorr}

Schnorr's signature is the template for ML-DSA, and the cryptography series [develops it fully](/schnorr-dsa-and-ecdsa). Here it is again with small numbers, because the lattice version copies every step, including one that breaks.

Work in a group of prime order $q$ generated by $g$. The secret key is a random $x \in \mathbb{Z}_q$ and the public key is $X = g^x$. The prover shows the verifier, in three messages, that she holds $x$:

1. **Commit.** Pick a fresh random $y \in \mathbb{Z}_q$ and send $w = g^y$.
2. **Challenge.** The verifier sends a random $c \in \mathbb{Z}_q$.
3. **Respond.** Send $z = y + c x \bmod q$.

The verifier accepts if $g^z = w X^c$. An honest prover always passes, since $g^{y + c x} = g^y (g^x)^c$.

**The toy group.** Modulo 23, the powers of $g = 4$ are

$$
1, 4, 16, 18, 3, 12, 2, 8, 9, 13, 6,
$$

and the next power, $4^{11}$, is 1 again, so 4 generates a group of order $q = 11$. Let the secret be $x = 7$, so $X = 4^7 = 8$. The prover picks $y = 3$ and commits $w = 4^3 = 64 \bmod 23 = 18$. The verifier challenges with $c = 5$, and the response is $z = 3 + 5 \cdot 7 = 38 \bmod 11 = 5$. To check, the verifier computes $4^5 = 12$ and, using $8 = 4^7$, $8^5 = 4^{35} = 4^{35 \bmod 11} = 4^2 = 16$, so $w X^c = 18 \cdot 16 = 288 \bmod 23 = 12$. The two sides agree.

![Two columns, Prover knowing x = 7 and Verifier knowing X = 8. Three horizontal arrows between them: commit w = 4 cubed = 18 from prover to verifier, challenge c = 5 back, and respond z = 3 + 5 times 7 mod 11 = 5. Below, the verifier's check: 4 to the 5 is 12 and 18 times 8 to the 5 is 12, modulo 23, so it accepts.](figures/schnorr-conversation.svg)

*Figure 2. Schnorr identification in the group generated by 4 modulo 23.*

**Why the response reveals nothing.** For fixed $c$ and $x$, the map $y \mapsto y + c x \bmod q$ is a bijection of $\mathbb{Z}_q$. Since $y$ is uniform and never reused, $z$ is uniformly distributed over $\mathbb{Z}_q$ for every value of $x$. The random $y$ acts as a one-time pad on $c x$.

**A simulator.** A whole conversation $(w, c, z)$ can be produced without knowing $x$, by choosing the last two values first: pick $c$ and $z$ at random and set $w = g^z X^{-c}$. With $c = 8$ and $z = 2$, $X^{-8} = 4^{-56} = 4^{-56 \bmod 11} = 4^{10} = 6$, so $w = 16 \cdot 6 = 96 \bmod 23 = 4$; the verifier's check $4^2 = 16 = 4 \cdot 8^8 \bmod 23$ passes. These fake transcripts have exactly the distribution of real ones, so a real transcript tells an honest verifier nothing it could not have produced itself. This property is called **honest-verifier zero knowledge**.

The simulator works only because it chooses $c$ *before* $w$. A prover who knew the challenge in advance could do the same and pass without knowing $x$. The security of the protocol therefore rests on the challenge being out of the prover's control and fixed after the commitment.

## Fiat-Shamir and the danger of a repeated nonce {#fiat-shamir}

Fiat and Shamir (CRYPTO 1986) removed the verifier. The prover computes the challenge herself, by hashing the commitment together with the message:

$$
c = \mathrm{Hash}(w \,\Vert\, M),
$$

and the signature is $(c, z)$. A hash cannot be predicted before its input is fixed, so the prover is committed to $w$ before she learns $c$, as in the conversation, and including $M$ binds the signature to the message. The verifier rebuilds $w' = g^z X^{-c}$ and accepts if $\mathrm{Hash}(w' \Vert M) = c$. Sending $c$ instead of $w$ saves space, since a challenge can be much shorter than a group element. EdDSA, and its common instance Ed25519, is this scheme on the Edwards form of Curve25519, with the nonce derived deterministically.

The program runs the conversation of Figure 2, the simulator, and a Fiat-Shamir signature with SHA-256 reduced modulo 11 as the hash. It also does something a signer must never do: it reuses $y$.

```python title="schnorr_toy.py"
# Schnorr identification and signatures in the group of order 11 inside Z_23*.
# A toy for learning; real systems use a vetted signature library.
import hashlib
p, q, g = 23, 11, 4
print("powers of 4:", [pow(g, i, p) for i in range(q + 1)])
x = 7; X = pow(g, x, p)                       # secret key, public key
y = 3; w = pow(g, y, p)                       # commitment
c = 5; z = (y + c * x) % q                    # challenge, response
print("X =", X, " w =", w, " z =", z,
      " g^z =", pow(g, z, p), " w*X^c =", w * pow(X, c, p) % p)
cs, zs = 8, 2                                 # simulator: pick c and z first
ws = pow(g, zs, p) * pow(X, -cs, p) % p
print("simulated w =", ws, " accepted:", pow(g, zs, p) == ws * pow(X, cs, p) % p)
c2 = 9; z2 = (y + c2 * x) % q                 # the same y used again
print("z2 =", z2, " recovered x =", (z - z2) * pow(c - c2, -1, q) % q)


def H(w, msg):                                # Fiat-Shamir: the hash is the verifier
    return int.from_bytes(hashlib.sha256(bytes([w]) + msg).digest(), "big") % q


msg = b"pay Bob 10"
c = H(w, msg); z = (y + c * x) % q            # signature (c, z)
w_back = pow(g, z, p) * pow(X, -c, p) % p     # verifier rebuilds w
print("signature:", (c, z), " verifies:", H(w_back, msg) == c)
```

```text output-of="schnorr_toy"
powers of 4: [1, 4, 16, 18, 3, 12, 2, 8, 9, 13, 6, 1]
X = 8  w = 18  z = 5  g^z = 12  w*X^c = 12
simulated w = 4  accepted: True
z2 = 0  recovered x = 7
signature: (3, 2)  verifies: True
```

**Nonce reuse.** If the same $y$ answers two different challenges $c_1 \ne c_2$, subtracting the responses cancels it:

$$
\begin{aligned}
z_1 - z_2 &= (c_1 - c_2)\, x,\\
x &= \frac{z_1 - z_2}{c_1 - c_2} \bmod q .
\end{aligned}
$$

In the program the second challenge is $c_2 = 9$, so $z_2 = 3 + 63 = 66 \bmod 11 = 0$, and

$$
\begin{aligned}
x &= 5 \cdot (-4)^{-1} = 5 \cdot 7^{-1}\\
&= 5 \cdot 8 = 40 \bmod 11 = 7 .
\end{aligned}
$$

The nonce is the one-time pad that hides $c x$, and a pad used twice cancels. This is how the ECDSA signing key of the PlayStation 3 was extracted in 2010: the console signed with a fixed nonce. ML-DSA removes this danger: its mask comes from a hash of secret-key material and the message, into which fresh random bytes can be mixed as well, an idea the cryptography series discusses for [deterministic and hedged nonces](/schnorr-dsa-and-ecdsa#nonce-generation).

<Quiz id="q4" />

<Quiz id="q5" />

## Moving Schnorr onto a lattice {#lattice-schnorr}

To move Schnorr onto a lattice, replace the exponentiation $y \mapsto g^y$ by a linear map $y \mapsto A y$ applied to a *short* $y$. The one-wayness then comes from lattice problems instead of discrete logarithms. Lyubashevsky introduced the approach in 2009 under the name Fiat-Shamir with aborts and refined it in 2012; the module version below is the form that Dilithium, and so ML-DSA, uses.

The arithmetic happens in the ring $R_q = \mathbb{Z}_q[x]/(x^n + 1)$ from [ML-KEM](/from-regev-to-ml-kem). The size of an element is measured by its largest coefficient, $\lVert v \rVert_\infty$, with every coefficient taken in its centred form in $(-q/2, q/2]$. For a vector of polynomials, $\lVert v \rVert_\infty$ is the largest coefficient of any of them.

- **Keys.** $A \in R_q^{k \times \ell}$ is a uniformly random public matrix. The secrets $s_1 \in R_q^{\ell}$ and $s_2 \in R_q^{k}$ have coefficients in $[-\eta, \eta]$, and the public key includes $t = A s_1 + s_2$, which is a [Module-LWE](/learning-with-errors) instance: it looks uniform to anyone who does not know $s_1$.
- **Commit.** Pick $y \in R_q^{\ell}$ with coefficients uniform in $[-{\gamma}_1, {\gamma}_1]$ and compute $w = A y$.
- **Challenge.** $c = \mathrm{Hash}(w \Vert M)$, read as a polynomial in which $\tau$ coefficients are $\pm 1$ and all the others are 0.
- **Respond.** $z = y + c s_1$.

**How big $c s_1$ can be.** Multiplying a polynomial by $x^j$ in $R_q$ rotates its coefficients $j$ places and flips the sign of those that wrap past $x^n$. So each coefficient of $c s_1$ is a sum of $\tau$ coefficients of $s_1$ with signs, each at most $\eta$ in size, and

$$
\lVert c s_1 \rVert_\infty \le \tau \eta = \beta, \qquad \lVert z \rVert_\infty \le {\gamma}_1 + \beta .
$$

For ML-DSA-44, $\tau = 39$ and $\eta = 2$ give $\beta = 78$.

**Verification almost works.** The verifier knows $A$, $t$, $c$ and $z$, and computes

$$
\begin{aligned}
A z - c t &= A y + c A s_1 - c A s_1 - c s_2 \\
&= w - c s_2 .
\end{aligned}
$$

That is the commitment plus a small error, with $\lVert c s_2 \rVert_\infty \le \beta$ by the same argument. Hashing it does not reproduce $c$. The cure is to hash only the high-order part of each coefficient of $w$, which a small error rarely changes; the next chapter builds that machinery. A forger, meanwhile, has to find a short $z$ that satisfies a linear relation modulo $q$, which is an instance of the Module-SIS problem (short integer solution), believed hard for classical and quantum computers alike.

**The leak.** Look at one coefficient. Its mask $y$ is uniform on the $2{\gamma}_1 + 1$ integers from $-{\gamma}_1$ to ${\gamma}_1$, and the matching coefficient $u$ of $c s_1$ is a fixed number with $|u| \le \beta$. The published $z = y + u$ is uniform on the shifted interval from $-{\gamma}_1 + u$ to ${\gamma}_1 + u$. In group Schnorr the same shift was invisible, because $\mathbb{Z}_q$ wraps around and has no ends. An interval has ends, and their positions give $u$ away. Each published coefficient tells the attacker that

$$
z - {\gamma}_1 \le u \le z + {\gamma}_1 ,
$$

which rules something out whenever $z$ lies within $\beta$ of an edge. The attacker knows $c$, so $u$ is a known linear combination of the coefficients of $s_1$, and enough of these inequalities pin $s_1$ down.

![Three rows of squares above a number line from minus 10 to 10. The blue top row, for u = +2, covers the 17 values from minus 6 to 10. The amber dashed middle row, for u = minus 2, covers minus 10 to 6. Red arrows point at the right end of the blue row, marked only u = +2, and the left end of the amber row, marked only u = minus 2. A green bottom row and a green shaded band mark the accepted values with absolute value below 6, from minus 5 to 5.](figures/shifted-intervals.svg)

*Figure 3. With ${\gamma}_1 = 8$ and $\beta = 2$, a response near either end of its interval identifies the shift. Only the window in the middle is shared by every shift.*

The program puts this into practice in the ring $\mathbb{Z}_{97}[x]/(x^4 + 1)$ with $k = \ell = 1$, $\eta = 1$, $\tau = 2$ and ${\gamma}_1 = 8$, so $\beta = 2$ as in Figure 3. The secret $s_1$ has $3^4 = 81$ possible values. The attacker keeps every candidate that explains all the signatures seen so far, meaning $\lVert z - c s \rVert_\infty \le {\gamma}_1$ for each of them, and ignores $t$. In a toy this small $t$ alone would give the key away by trying all 81 candidates, so the program measures only what signatures reveal. The `reject` switch already includes the repair from the next section.

```python id="leak-core"
def sign(msg, reject):
    while True:
        y = [rng.randint(-G1, G1) for _ in range(N)]
        w = [v % Q for v in mul(a, y)]
        c = challenge(w, msg)
        z = [u + v for u, v in zip(y, mul(c, s1))]
        if not reject or max(map(abs, z)) < G1 - BETA:
            return c, z, w


def survivors(sigs):                 # the secrets in [-1, 1]^4 that every signature allows
    box = itertools.product(range(-ETA, ETA + 1), repeat=N)
    return [s for s in box if all(max(map(abs, (u - v for u, v in zip(z, mul(c, s))))) <= G1
                                  for c, z, _ in sigs)]


for reject in (False, True):
    sigs = [sign(b"msg %d" % i, reject) for i in range(40)]
    print("with rejection:" if reject else "no rejection:",
          "largest |z| =", max(max(map(abs, z)) for _, z, _ in sigs))
    left = [len(survivors(sigs[:n])) for n in (0, 5, 10, 20, 40)]
    print("  candidates left after 0, 5, 10, 20, 40 signatures:", left)
    print("  the only survivor is s1:", survivors(sigs) == [tuple(s1)])
```

<details><summary>Full program: lattice Schnorr with and without rejection</summary>

```python title="lattice_leak.py"
# Schnorr on a lattice in the ring Z_97[x]/(x^4 + 1), with and without rejection.
# A toy for learning; real systems use a vetted ML-DSA library.
import hashlib
import itertools
import random
Q, N, ETA, TAU, G1 = 97, 4, 1, 2, 8
BETA = TAU * ETA
rng = random.Random(2026)


def mul(a, b):                       # product in Z[x]/(x^4 + 1): x^4 wraps to -1
    r = [0] * N
    for i in range(N):
        for j in range(N):
            r[(i + j) % N] += a[i] * b[j] * (1 if i + j < N else -1)
    return r


def challenge(w, msg):               # TAU coefficients +1 or -1, placed by hashing w and M
    h = hashlib.shake_256(bytes(w) + msg).digest(16)
    c, spots = [0] * N, sorted(range(N), key=lambda i: h[i])[:TAU]
    for i in spots:
        c[i] = 1 if h[8 + i] & 1 else -1
    return c


a = [rng.randrange(Q) for _ in range(N)]                  # public A (here k = l = 1)
s1 = [rng.randint(-ETA, ETA) for _ in range(N)]           # secret
s2 = [rng.randint(-ETA, ETA) for _ in range(N)]
t = [(u + v) % Q for u, v in zip(mul(a, s1), s2)]          # public key: t = A s1 + s2


def sign(msg, reject):
    while True:
        y = [rng.randint(-G1, G1) for _ in range(N)]
        w = [v % Q for v in mul(a, y)]
        c = challenge(w, msg)
        z = [u + v for u, v in zip(y, mul(c, s1))]
        if not reject or max(map(abs, z)) < G1 - BETA:
            return c, z, w


def survivors(sigs):                 # the secrets in [-1, 1]^4 that every signature allows
    box = itertools.product(range(-ETA, ETA + 1), repeat=N)
    return [s for s in box if all(max(map(abs, (u - v for u, v in zip(z, mul(c, s))))) <= G1
                                  for c, z, _ in sigs)]


for reject in (False, True):
    sigs = [sign(b"msg %d" % i, reject) for i in range(40)]
    print("with rejection:" if reject else "no rejection:",
          "largest |z| =", max(max(map(abs, z)) for _, z, _ in sigs))
    left = [len(survivors(sigs[:n])) for n in (0, 5, 10, 20, 40)]
    print("  candidates left after 0, 5, 10, 20, 40 signatures:", left)
    print("  the only survivor is s1:", survivors(sigs) == [tuple(s1)])
c, z, w = sign(b"hello", True)
back = [(u - v) % Q for u, v in zip(mul(a, z), mul(c, t))]
print("A z - c t equals w:", back == w, "  equals w - c s2:",
      back == [(u - v) % Q for u, v in zip(w, mul(c, s2))])
allc = [c for c in itertools.product((-1, 0, 1), repeat=N) if sum(map(abs, c)) == TAU]
print("largest |c s1| over all", len(allc), "challenges:",
      max(max(map(abs, mul(c, s1))) for c in allc), "= beta =", BETA)
```

</details>

```text output-of="lattice_leak"
no rejection: largest |z| = 10
  candidates left after 0, 5, 10, 20, 40 signatures: [81, 42, 8, 1, 1]
  the only survivor is s1: True
with rejection: largest |z| = 5
  candidates left after 0, 5, 10, 20, 40 signatures: [81, 81, 81, 81, 81]
  the only survivor is s1: False
A z - c t equals w: False   equals w - c s2: True
largest |c s1| over all 24 challenges: 2 = beta = 2
```

Without rejection, 20 signatures leave a single candidate, and it is the secret. The responses reach $|z| = 10 = {\gamma}_1 + \beta$, the far edge of an interval shifted by the full $\beta$. The last two lines confirm the verification mismatch, $A z - c t = w - c s_2$, and the bound $\lVert c s_1 \rVert_\infty \le \beta$, which this secret attains for some challenges.

<Quiz id="q6" />

## Rejection sampling hides the shift {#rejection}

Figure 3 suggests the repair. All the shifted intervals share a window in the middle, and inside it no value of $z$ favours one shift over another. So the signer publishes $z$ only when every coefficient falls in that window. Otherwise it discards the attempt, picks a fresh $y$, and tries again.

**The rule.** Accept only if $\lVert z \rVert_\infty < {\gamma}_1 - \beta$. Per coefficient, the accepted values form the window

$$
\begin{aligned}
W &= \{ z \in \mathbb{Z} : |z| < {\gamma}_1 - \beta \},\\
|W| &= 2({\gamma}_1 - \beta) - 1,
\end{aligned}
$$

while $y$ ranges over the set $I$ of $2{\gamma}_1 + 1$ integers from $-{\gamma}_1$ to ${\gamma}_1$.

> [!THEOREM] Rejection hides the shift
> Let $y$ be uniform on $I$ and $u$ any fixed integer with $|u| \le \beta$. Then $z = y + u$ lands in $W$ with probability $|W| / (2{\gamma}_1 + 1)$, the same for every $u$, and conditioned on landing in $W$ it is uniform on $W$. Applied to every coefficient, an accepted response vector is uniform on the box $W^{n\ell}$, whatever $s_1$ and $c$ are.

> [!PROOF]
> Take any $z \in W$, so $|z| \le {\gamma}_1 - \beta - 1$. Then $|z - u| \le {\gamma}_1 - 1 < {\gamma}_1$, so $y = z - u$ lies in $I$, and it is the only mask that produces $z$. Hence $\Pr[y + u = z] = 1/(2{\gamma}_1 + 1)$ for every $z \in W$, a value that does not involve $u$. Summing over the $|W|$ values gives the acceptance probability, and dividing by it gives the conditional probability $1/|W|$ for each value. The masks of different coefficients are independent, so the same holds for the whole vector.

In the toy setting, ${\gamma}_1 = 8$ and $\beta = 2$ give a window of the 11 values from $-5$ to 5 inside 17 possible masks. Each coefficient passes with probability $11/17$ for every shift, and an accepted coefficient takes each of the 11 values with probability $1/11$. That is why, in the previous program, all 81 candidates survived every accepted signature: each accepted $|z|$ is at most 5, and every candidate $s$ has $|c s|$ at most 2 in each coefficient, so $|z - c s| \le 7 < 8$ and every candidate explains every signature. The program below counts the distributions exactly with fractions and then turns to the ML-DSA-44 parameters.

```python title="accept.py"
# Rejection sampling, counted exactly: the accepted z does not depend on the secret shift u.
from fractions import Fraction
import math
G1, BETA = 8, 2
I = range(-G1, G1 + 1)                      # y is uniform on these 2*G1 + 1 values
W = range(-(G1 - BETA) + 1, G1 - BETA)      # accept only |z| < G1 - BETA
for u in range(-BETA, BETA + 1):
    dist = [Fraction(sum(y + u == z for y in I), len(I)) for z in W]
    print("u =", u, " Pr[accept] =", sum(dist), " Pr[z | accept] = 1/%d for every z:" % len(W),
          all(d / sum(dist) == Fraction(1, len(W)) for d in dist))

# ML-DSA-44 in FIPS 204: n = 256, l = k = 4, tau = 39, eta = 2,
# gamma1 = 2^17, gamma2 = (q - 1)/88 with q = 8380417
n, l, k, beta, g1, g2 = 256, 4, 4, 39 * 2, 2 ** 17, (8380417 - 1) // 88
exact = ((2 * (g1 - beta) - 1) / (2 * g1 + 1)) ** (n * l)
fips = ((2 * (g1 - beta) - 1) / (2 * g1)) ** (n * l)       # FIPS 204 masks: 2*g1 values
approx = (1 - beta / g1) ** (n * l)
low = (1 - beta / g2) ** (n * k)
print(f"z check: exact {exact:.3f}  FIPS masks {fips:.3f}  approx {approx:.3f}"
      f"  e^(-n l beta/g1) {math.exp(-n * l * beta / g1):.3f}")
both = approx * low
print(f"low-bits check {low:.3f}  both {both:.3f}  mean attempts {1 / both:.2f}")
```

```text output-of="accept"
u = -2  Pr[accept] = 11/17  Pr[z | accept] = 1/11 for every z: True
u = -1  Pr[accept] = 11/17  Pr[z | accept] = 1/11 for every z: True
u = 0  Pr[accept] = 11/17  Pr[z | accept] = 1/11 for every z: True
u = 1  Pr[accept] = 11/17  Pr[z | accept] = 1/11 for every z: True
u = 2  Pr[accept] = 11/17  Pr[z | accept] = 1/11 for every z: True
z check: exact 0.539  FIPS masks 0.541  approx 0.544  e^(-n l beta/g1) 0.544
low-bits check 0.432  both 0.235  mean attempts 4.26
```

![A flow chart. Four boxes stacked vertically: sample a fresh mask y with coefficients between minus gamma1 and gamma1; commit w = A y; challenge c = H of w and M; respond z = y + c s1. A diamond asks whether the largest coefficient of z is below gamma1 minus beta. The yes branch leads down to output (c, z). The no branch, in red, is labelled discard and start again and loops back up to the first box.](figures/aborts-loop.svg)

*Figure 4. Fiat-Shamir with aborts. A rejected attempt is thrown away and never published.*

**How often it passes.** Per coefficient the pass probability is

$$
\frac{2({\gamma}_1 - \beta) - 1}{2{\gamma}_1 + 1} \approx 1 - \frac{\beta}{{\gamma}_1},
$$

and since all $n\ell$ coefficients of $z$ must pass, a whole attempt succeeds with probability about

$$
\left(1 - \frac{\beta}{{\gamma}_1}\right)^{n\ell} \approx e^{-n\ell\beta/{\gamma}_1}.
$$

**Choosing ${\gamma}_1$.** A large ${\gamma}_1$ makes rejections rare. It also makes $z$ longer, which helps a forger, since Module-SIS gets easier when longer solutions are allowed, and it makes the signature bigger, since each coefficient of $z$ needs more bits. ML-DSA picks ${\gamma}_1$ so that a signature takes a handful of attempts on average.

**A second check.** The verifier of ML-DSA works with $w - c s_2$, as the previous section showed, and to make sure it can still recover the high-order part of $w$, the signer also rejects when the low-order part of $w - c s_2$ is too close to a rounding boundary. The next chapter defines that check. It uses a second parameter ${\gamma}_2$ and passes with probability about $(1 - \beta/{\gamma}_2)^{nk}$.

**ML-DSA-44 in numbers.** The parameters are $n = 256$, $\ell = k = 4$, $\tau = 39$, $\eta = 2$, so $\beta = 78$, with ${\gamma}_1 = 2^{17} = 131072$ and ${\gamma}_2 = (q - 1)/88 = 95232$ for $q = 8380417$. Then $n\ell = nk = 1024$, and the program's last two lines give the pass probabilities of the $z$ check and of the low-bits check:

$$
\begin{aligned}
(1 - 78/131072)^{1024} &\approx 0.544,\\
(1 - 78/95232)^{1024} &\approx 0.432 .
\end{aligned}
$$

Counting exactly with the $2{\gamma}_1 + 1$ masks of this chapter gives 0.539; FIPS 204 draws masks from the $2{\gamma}_1$ values $-{\gamma}_1 + 1, \dots, {\gamma}_1$, which gives 0.541. Both checks together pass with probability about $0.544 \times 0.432 \approx 0.235$, so a signature takes about $1/0.235 \approx 4.26$ attempts on average. FIPS 204 lists 4.25 expected repetitions for ML-DSA-44.

**Variable time is safe here.** ML-DSA signing is a loop that runs a random number of times, which usually alarms anyone who worries about timing attacks. The theorem shows that the acceptance probability of the $z$ check is the same for every secret, so the number of attempts follows a geometric distribution whose parameter does not depend on $s_1$, and watching the running time reveals nothing about the key. What must stay secret are the rejected attempts themselves: a discarded $z$ is exactly the kind of edge value that leaks.

**Do not trim $\beta$.** The argument needs $\beta$ to bound every possible $|u|$. A designer who used a smaller number in the test, to reject less often, would let $z$ out of the shared window for the secrets and challenges with a larger coefficient of $c s_1$, and those signatures would expose an edge again. The bound $\beta = \tau\eta$ is a worst case, and the proof of the theorem needs exactly that worst case.

> [!DEEPER] Going deeper: Gaussian masks or uniform boxes
> Lyubashevsky's 2012 scheme drew $y$ from a discrete Gaussian and accepted with a probability equal to a ratio of two Gaussian densities, chosen so that the accepted $z$ follows a centred Gaussian independent of $c s_1$. Gaussians fit this purpose better than boxes and give smaller signatures. Dilithium chose uniform boxes all the same: the rejection test becomes one integer comparison per coefficient, with no floating point and no sampling from a bell curve, and constant-time code is far easier to write. That engineering choice is a large part of why ML-DSA is the default lattice signature and FN-DSA, which cannot avoid Gaussian sampling, is the specialist.

<Quiz id="q7" />

<Quiz id="q8" />

## A last exercise: ML-DSA-65 {#exercise}

ML-DSA-65 uses $n = 256$, $\ell = 5$, $k = 6$, $\tau = 49$, $\eta = 4$, ${\gamma}_1 = 2^{19}$ and ${\gamma}_2 = (q - 1)/32$. Estimate the expected number of signing attempts from the two approximate pass probabilities, and compare it with the 5.1 that FIPS 204 lists.

> [!SOLUTION] Show solution
> 1. The bound is $\beta = \tau\eta = 49 \cdot 4 = 196$, with ${\gamma}_1 = 524288$ and ${\gamma}_2 = 8380416/32 = 261888$.
> 2. The response has $n\ell = 1280$ coefficients, so the $z$ check passes with probability about
>
>    $$
>    (1 - 196/524288)^{1280} \approx 0.620 .
>    $$
>
> 3. The low-bits check covers $nk = 1536$ coefficients and passes with probability about
>
>    $$
>    (1 - 196/261888)^{1536} \approx 0.317 .
>    $$
>
> 4. Both pass with probability about $0.620 \times 0.317 \approx 0.196$, so the expected number of attempts is about $1/0.196 \approx 5.1$, the value FIPS 204 lists.

The ML-DSA verifier still cannot recompute $w$ from $A z - c t$, and its public key is still too large. The [next chapter](/ml-dsa-and-falcon) fixes both with high bits, low bits and hints, assembles ML-DSA from them, and then returns to hash-and-sign to see how FN-DSA makes trapdoor signing safe.
