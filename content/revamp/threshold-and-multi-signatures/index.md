---
title: "Threshold Signatures and Schnorr Multi-Signatures"
slug: "threshold-and-multi-signatures"
date: "2026-12-24"
updated: "2026-12-24"
description: "How several parties produce one ordinary signature under one public key: threshold Schnorr by Lagrange interpolation, why ECDSA needs multiplicative-to-additive conversion, distributed key generation with Feldman commitments, the rogue-key attack, MuSig and MuSig2, and FROST as RFC 9591 specifies it."
tags: [cryptography, threshold-signatures, shamir-secret-sharing, threshold-ecdsa, multiplicative-to-additive, distributed-key-generation, feldman-vss, multi-signatures, musig, musig2, frost]
series: "cryptography"
series_order: 58
teaches: [crypto-threshold-signature-definition, crypto-threshold-schnorr, crypto-threshold-nonces, crypto-threshold-ecdsa-obstacles, crypto-mta-conversion, crypto-gg18-threshold-ecdsa, crypto-threshold-ecdsa-protocols, crypto-threshold-implementation-attacks, crypto-feldman-vss, crypto-pedersen-dkg, crypto-dkg-bias-gjkr, crypto-multisignature-definition, crypto-musig-plain-public-key-model, crypto-wagner-attack-on-multisignatures, crypto-musig2, crypto-frost-rfc9591]
mentions: [shamir-secret-sharing, lagrange-interpolation, schnorr-signatures, ecdsa, musig-multisignatures, threshold-schnorr-frost, crypto-paillier-encryption, crypto-oblivious-transfer, crypto-pedersen-commitment, forking-lemma, bip-340, bls-signatures, crypto-aggregate-signatures]
prerequisites: [finite-fields, gcd-and-modular-inverses, groups-for-cryptography, schnorr-dsa-and-ecdsa, eddsa-and-ed25519, pairings-and-bls-signatures]
merged_from: []
---

An exchange that keeps its customers' coins under one private key has one key to steal, one to lose and one person who could misuse it. A certificate authority's root key, a software vendor's code-signing key and the key that signs a DNS zone have the same weakness: a single machine or a single person is a single point of failure. The obvious remedy is several keys and a rule such as "two of these three must sign". That rule, however, has to be explained to every verifier, and every verifier has to check several signatures.

This chapter shows how a group can produce one ordinary signature under one ordinary public key while no member ever holds the private key. Two settings appear. In a **threshold** scheme any $t$ of $n$ parties can sign. In a **multi-signature** scheme all $n$ parties sign the same message. Both rest on the linearity of Schnorr signatures, and ECDSA, which lacks it, shows how much harder the problem becomes without it.

**Prerequisites:** [Schnorr signatures, MuSig and the rogue-key attack](/schnorr-dsa-and-ecdsa#musig), [ECDSA](/schnorr-dsa-and-ecdsa#ecdsa), [polynomials over a field and Shamir's idea](/finite-fields#why-fields), [modular inverses](/gcd-and-modular-inverses), why [EdDSA derives its nonces from the message](/eddsa-and-ed25519), and [BLS aggregation](/pairings-and-bls-signatures) for contrast.

## What a threshold signature promises {#definition}

The goal is to divide a signing key among $n$ parties in such a way that every group of $t$ of them can sign together, while a group of $t - 1$ or fewer can neither sign nor learn anything about the key. The signature that comes out must look exactly like one made by a single signer with the whole key.

> [!DEFINITION] A $(t, n)$ threshold signature scheme
> - **Key generation**, usually a distributed protocol (DKG) with no trusted dealer, outputs one public key $pk$ and a private share $sk_i$ for each party $i = 1, \dots, n$.
> - **Threshold signing** is an interactive protocol run by any set $S$ of at least $t$ parties on a message $m$. It outputs a signature $\sigma$.
> - **Verification** is the verification algorithm $\mathrm{Vrfy}(pk, m, \sigma)$ of the underlying scheme, unchanged.
>
> The scheme is **unforgeable** if an adversary that corrupts fewer than $t$ parties, and takes part in as many signing sessions as it likes, cannot produce a valid signature on any message that no honest party agreed to sign.

The last bullet of the definition, that verification is unchanged, is what makes threshold signatures attractive. A verifier needs no knowledge of $t$, $n$ or the parties; it holds one public key and checks one signature with ordinary software. A policy written out explicitly, such as a script that lists three public keys and demands two signatures, shows every verifier the keys, the rule and the signatures, and it costs space for each of them.

<Quiz id="q1" />

## Splitting a key with a polynomial {#shamir}

The tool for splitting is Shamir's secret sharing, met briefly in the [finite-fields chapter](/finite-fields#why-fields) and treated fully in the chapter on secret sharing and multi-party computation later in the series. Here only the polynomial version is needed.

To share a key $sk$ modulo a prime $q$, the dealer picks a polynomial $f$ of degree $t - 1$ with $f(0) = sk$ and random other coefficients, and gives party $i$ the share $sk_i = f(i)$. Any $t$ points determine a polynomial of degree $t - 1$, so any $t$ parties together determine $f$ and hence $sk$. Fewer than $t$ points fit a polynomial with every possible constant term, each equally likely, so they reveal nothing about $sk$. Adi Shamir published the scheme in 1979.

The $t$ parties of a set $S$ never need to rebuild $f$ itself. They need only its value at $0$, which is a fixed linear combination of their shares:

$$
\begin{aligned}
f(0) &= \sum_{i \in S} \lambda_i\, f(i),\\
\lambda_i &= \prod_{\substack{j \in S\\ j \ne i}} \frac{0 - j}{i - j} \pmod q .
\end{aligned}
$$

The numbers $\lambda_i$ are the **Lagrange coefficients** of the set $S$. Take $q = 11$, $t = 2$ and the line $f(X) = 3 + 2X$, so the key is $sk = 3$ and the three shares are $f(1) = 5$, $f(2) = 7$ and $f(3) = 9$. For the set $S = \{1, 3\}$, using $2^{-1} \equiv 6 \pmod{11}$,

$$
\begin{aligned}
\lambda_1 &= \frac{0 - 3}{1 - 3} = 3 \cdot 2^{-1} = 18 \equiv 7,\\
\lambda_3 &= \frac{0 - 1}{3 - 1} = -2^{-1} = -6 \equiv 5,
\end{aligned}
$$

and indeed $7 \cdot 5 + 5 \cdot 9 = 80 \equiv 3 = sk$. The coefficients depend on which parties take part: the set $\{1, 2\}$ uses $\lambda_1 = 2$ and $\lambda_2 = 10$ instead. Every protocol in this chapter must therefore fix the signer set before anyone computes with $\lambda_i$.

## Threshold Schnorr by linearity {#threshold-schnorr}

Recall Schnorr signatures over a group of prime order $q$ generated by $g$. The signer has key $sk$ and public key $pk = g^{sk}$. To sign $m$ it picks a fresh nonce $k$ and computes

$$
\begin{aligned}
R &= g^k, \qquad c = H(R, m, pk),\\
s &= k + c \cdot sk \pmod q,
\end{aligned}
$$

and the signature is $(R, s)$. A verifier accepts when $g^s = R \cdot pk^c$.

The response $s$ is linear in the two secrets $k$ and $sk$. Suppose the key is Shamir-shared on a polynomial $f$ and the nonce is shared on a second polynomial $k(X)$ of the same degree, with $k(0) = k$. Each signer $i$ computes, from its own two shares only,

$$
s_i = k_i + c \cdot sk_i .
$$

These $s_i$ are the values at $X = i$ of the polynomial $k(X) + c\, f(X)$, whose constant term is $k + c \cdot sk = s$. Lagrange interpolation over any $t$ of them gives $s = \sum_{i \in S} \lambda_i s_i$, and no signer ever sees another signer's key share. Stinson and Strobl gave this construction with a security proof in 2001.

Continue the example in the toy group of the Schnorr chapter, $p = 23$ and $q = 11$ with $g = 2$. The key is $sk = 3$ on $f(X) = 3 + 2X$, so $pk = 2^3 = 8$. The nonce is $k = 5$ on $k(X) = 5 + 4X$, so $R = 2^5 = 32 \equiv 9$. Let $c = 4$ stand in for the hash, to keep the numbers small. The shares $s_i$ lie on $k(X) + 4 f(X) = 17 + 12X \equiv 6 + X$, which gives $s_1 = 7$, $s_2 = 8$ and $s_3 = 9$. Signers 1 and 3 combine their shares with the coefficients found above:

$$
\begin{aligned}
s &= 7 \cdot 7 + 5 \cdot 9 = 94 \equiv 6,\\
k + c \cdot sk &= 5 + 4 \cdot 3 = 17 \equiv 6 .
\end{aligned}
$$

The verifier computes $g^6 = 64 \equiv 18$ and $R \cdot pk^4 = 9 \cdot 8^4$. Since $8^4 = 4096 = 178 \cdot 23 + 2$, the right side is $9 \cdot 2 = 18$, and the signature is accepted.

![A grid with columns X = 0, signer 1, signer 2 and signer 3 and rows for the key, the nonce and the share of s, modulo 11. The key row reads 3, 5, 7, 9, the nonce row 5, 9, 2, 6 and the s row 6, 7, 8, 9. The X = 0 column is shaded because nobody holds it. Arrows lead from the s shares 7 and 9 of signers 1 and 3 to a box showing the combination 7 times 7 plus 5 times 9 equals 94, which is 6 modulo 11.](figures/threshold-shares.svg)

*Figure 1. Every row is a line modulo 11, and the s row is the nonce row plus 4 times the key row. Two signers recover the value at X = 0 without anyone holding that column.*

The program repeats the calculation for every pair of signers. It is a toy for learning, like every program in this chapter; real systems use a vetted library and a group of about $2^{256}$ elements.

```python title="threshold_toy.py"
# Threshold Schnorr with t = 2 of n = 3 in the toy group p = 23, q = 11, g = 2.
# The challenge c = 4 stands in for a hash. For learning only.
p, q, g = 23, 11, 2
f = lambda i: (3 + 2 * i) % q            # key polynomial, f(0) = sk = 3
k = lambda i: (5 + 4 * i) % q            # nonce polynomial, k(0) = 5
pk, c = pow(g, f(0), p), 4

def lam(i, S):                           # Lagrange coefficient at 0
    out = 1
    for j in S:
        if j != i:
            out = out * (0 - j) * pow(i - j, -1, q) % q
    return out

s_share = {i: (k(i) + c * f(i)) % q for i in (1, 2, 3)}
print("shares s_i:", s_share)
for S in [(1, 2), (1, 3), (2, 3)]:
    R = 1
    for i in S:                          # R = product of R_i ^ lambda_i
        R = R * pow(pow(g, k(i), p), lam(i, S), p) % p
    s = sum(lam(i, S) * s_share[i] for i in S) % q
    ok = pow(g, s, p) == R * pow(pk, c, p) % p
    print(f"S = {S}: lambdas {[lam(i, S) for i in S]}, R = {R}, s = {s}, valid {ok}")
print("a nonce dealer who knows k = 5 recovers sk =", (s - 5) * pow(c, -1, q) % q)
```

```text id="threshold-out"
shares s_i: {1: 7, 2: 8, 3: 9}
S = (1, 2): lambdas [2, 10], R = 9, s = 6, valid True
S = (1, 3): lambdas [7, 5], R = 9, s = 6, valid True
S = (2, 3): lambdas [3, 9], R = 9, s = 6, valid True
a nonce dealer who knows k = 5 recovers sk = 3
```

Each pair uses different Lagrange coefficients and arrives at the same $s = 6$ and the same $R = 9$. The last line of the output belongs to the next section.

<Quiz id="q2" />

## Where the nonce comes from {#nonces}

The example quietly assumed that someone had shared the nonce. That raises two problems.

**Nobody may know $k$.** If a single dealer handed out the nonce shares, it would know $k$, and after seeing the signature it could solve $s = k + c \cdot sk$ for the key:

$$
\begin{aligned}
sk &= (s - k) \cdot c^{-1}\\
&= (6 - 5) \cdot 4^{-1} = 1 \cdot 3 = 3 \pmod{11}.
\end{aligned}
$$

One signature is enough. The nonce must therefore be generated jointly, in such a way that no coalition below the threshold learns it.

**$R$ must be computed without $k$.** The challenge $c$ depends on $R = g^k$, so the signers need $R$ before they can compute their shares. Each signer publishes $R_i = g^{k_i}$, and the Lagrange coefficients work in the exponent:

$$
\prod_{i \in S} R_i^{\lambda_i} = g^{\sum_{i \in S} \lambda_i k_i} = g^{k} = R .
$$

In the example $R_1 = 2^9 \equiv 6$ and $R_3 = 2^6 \equiv 18$, and $6^7 \cdot 18^5 \equiv 9$, which is $R$ again.

Signing therefore takes at least two rounds: one to publish nonce commitments and one to send the shares $s_i$. A simpler arrangement, which FROST uses, gives up on sharing the nonce on a polynomial. Each signer in $S$ picks its own random $k_i$, the group nonce is $k = \sum_{i \in S} k_i$ with $R = \prod_{i \in S} R_i$, and the Lagrange coefficient moves onto the key term, $s_i = k_i + c \lambda_i sk_i$. The sum of these $s_i$ is again $k + c \cdot sk$. Either way, a signer who may choose its $R_i$ after seeing everybody else's can steer $R$, and the [multi-signature section](#multisig) shows what an attacker does with that freedom.

<Quiz id="q3" />

## Why ECDSA resists splitting {#ecdsa}

An ECDSA signature with nonce $k$ and hash $h = H(m)$ is

$$
\begin{aligned}
R &= g^k, \qquad r = R_x \bmod q,\\
s &= k^{-1}\,(h + r \cdot sk) \bmod q,
\end{aligned}
$$

where $R_x$ is the $x$-coordinate of the curve point $R$. Write the response out as $s = k^{-1} h + r \cdot (k^{-1} \cdot sk)$ and two obstacles appear.

**The inverse of a shared value.** Shares of $k$ do not give shares of $k^{-1}$, because inversion is not linear. Modulo 11, split $k = 9$ into the additive shares 3 and 6. Then $3^{-1} + 6^{-1} = 4 + 2 = 6$, while $9^{-1} = 5$, since $9 \cdot 5 = 45 = 4 \cdot 11 + 1$.

**A product of two secrets.** Even with shares of $k^{-1}$ in hand, the term $k^{-1} \cdot sk$ multiplies two values that are both secret-shared. Adding shares, or multiplying a share by a public number such as $r$ or $h$, needs no communication. Multiplying two shared values does: $(a_1 + a_2)(b_1 + b_2)$ contains the cross terms $a_1 b_2$ and $a_2 b_1$, and no single party can compute either of them.

The hash plays no part in the difficulty: $h$ is public. Yehuda Lindell's two-party ECDSA protocol of 2017 already had to solve both problems, and every threshold ECDSA protocol since is organised around them.

![Two panels. The top one, Schnorr, shows s equals k plus c times sk, noting that k_i plus c times sk_i is a share of s and that no secret is multiplied by a secret. The bottom one, ECDSA, shows s equals k inverse times h plus r times sk, with k inverse highlighted, and notes that modulo 11 the shares 3 and 6 of k equals 9 have inverses adding to 6 while the inverse of 9 is 5, and that k inverse times sk is a product of two secrets.](figures/schnorr-vs-ecdsa.svg)

*Figure 2. Schnorr's response is linear in its secrets. ECDSA's needs an inverse and a product of secrets, which no party can compute alone.*

<Quiz id="q4" />

## Turning products into sums {#mta}

The workhorse of threshold ECDSA is a two-party subprotocol called **multiplicative-to-additive conversion**, or MtA. Alice holds a secret $a$ and Bob holds a secret $b$. At the end Alice holds $\alpha$ and Bob holds $\beta$ with

$$
\alpha + \beta = a\,b \pmod q,
$$

and neither has learned the other's input. A product of two secrets has become two additive shares, which the parties can then treat linearly.

One way to build it uses Paillier encryption, a public-key scheme in which ciphertexts can be combined without decryption: multiplying two ciphertexts adds the plaintexts, and raising a ciphertext to a known power multiplies the plaintext by it. Alice sends $\mathrm{Enc}(a)$ under her own Paillier key. Bob picks a random mask $\beta'$ and returns

$$
\mathrm{Enc}(a)^{b} \cdot \mathrm{Enc}(\beta') = \mathrm{Enc}(a b + \beta').
$$

Alice decrypts $\alpha = ab + \beta'$, and Bob keeps $\beta = -\beta'$. Bob sees only a ciphertext, and Alice sees only a masked product. Niv Gilboa introduced this kind of conversion in 1999, for two-party RSA key generation; it can be built from additively homomorphic encryption such as Paillier's or from oblivious transfer, in which a sender holds two values and a receiver learns exactly one of them without the sender learning which, and a later chapter treats it. Real protocols add zero-knowledge proofs that $a$, $b$ and $\beta'$ lie in the ranges the arithmetic needs.

**The GG18 protocol.** Rosario Gennaro and Steven Goldfeder (CCS 2018) built full $(t, n)$ threshold ECDSA from MtA with one further trick. They rename the nonce: the parties share a value $k$ and use $R = g^{k^{-1}}$. The response becomes

$$
s = k\,(h + r \cdot sk) = h\,k + r\,(k \cdot sk),
$$

which needs shares of $k$ and of the product $\sigma = k \cdot sk$, and no inverse of a shared value. The inverse has moved into $R$. To compute $g^{k^{-1}}$, each party also picks a random mask $\gamma_i$ and publishes $g^{\gamma_i}$. MtA on every pair gives shares of $\delta = k\gamma$, and the parties open $\delta$. This reveals nothing about $k$, since $\gamma$ is uniform and unknown. Then

$$
R = \Big(\prod_i g^{\gamma_i}\Big)^{\delta^{-1}} = g^{\gamma / (k \gamma)} = g^{k^{-1}} ,
$$

and each party sends $s_i = h\,k_i + r\,\sigma_i$, which add up to $s$. Every pair of parties runs MtA for $\delta$ and for $\sigma$, so a signature costs $O(n^2)$ messages. Lindell and Ariel Nof presented another full-threshold ECDSA protocol at the same conference.

The program below runs a two-party version in the toy group, with Paillier on primes small enough to read. It uses the shares 3 and 6 of $k = 9$ from the previous section, and the protocol never needs $9^{-1}$ as a shared value.

<details><summary>Full program: two-party signing in the style of GG18, with MtA by Paillier encryption</summary>

```python title="gg18_toy.py"
# Two-party ECDSA-style signing in the spirit of GG18, in the toy DSA group
# p = 23, q = 11, g = 2, with multiplicative-to-additive (MtA) conversion
# done by Paillier encryption on toy primes. For learning only: no proofs,
# no checks on the other party, numbers far too small.
import hashlib, math, random

p, q, g = 23, 11, 2
rng = random.Random(2026)                    # fixed seed: the output repeats

def paillier(P, Q):                          # key (N, lambda, mu) with generator N + 1
    N, lam = P * Q, math.lcm(P - 1, Q - 1)
    return N, lam, pow(lam, -1, N)

def enc(N, m):
    r = rng.randrange(1, N)
    while math.gcd(r, N) != 1:
        r = rng.randrange(1, N)
    return (1 + m * N) * pow(r, N, N * N) % (N * N)

def dec(key, c):
    N, lam, mu = key
    return (pow(c, lam, N * N) - 1) // N * mu % N

def mta(key, a, b):
    # The key's owner holds a, the other party b; alpha + beta = a*b mod q.
    N = key[0]
    c_a = enc(N, a)                          # owner -> other: Enc(a)
    beta0 = rng.randrange(N - q * q)         # mask, small enough not to wrap mod N
    c_ab = pow(c_a, b, N * N) * enc(N, beta0) % (N * N)   # Enc(a*b + beta0)
    return dec(key, c_ab) % q, -beta0 % q    # owner decrypts alpha; other keeps beta

key1, key2 = paillier(47, 59), paillier(53, 61)
x = {1: 4, 2: 9}                             # additive key shares, x = 13 = 2 mod q
k = {1: 3, 2: 6}                             # additive nonce shares
gam = {1: 7, 2: 2}                           # additive masks gamma
X = pow(g, sum(x.values()) % q, p)

def product_shares(u, v):                    # shares of (u1 + u2)(v1 + v2) mod q
    a12, b12 = mta(key1, u[1], v[2])         # party 1 owns key1
    a21, b21 = mta(key2, u[2], v[1])         # party 2 owns key2
    return {1: (u[1] * v[1] + a12 + b21) % q, 2: (u[2] * v[2] + b12 + a21) % q}

delta = product_shares(k, gam)               # shares of k * gamma
sigma = product_shares(k, x)                 # shares of k * x
d = sum(delta.values()) % q                  # delta = k * gamma is opened
Gam = pow(g, gam[1], p) * pow(g, gam[2], p) % p
R = pow(Gam, pow(d, -1, q), p)               # g^(gamma / (k gamma)) = g^(1/k)
r = R % q
h = int.from_bytes(hashlib.sha256(b"pay 5 coins").digest(), "big") % q
s = sum(h * k[i] + r * sigma[i] for i in (1, 2)) % q   # each party sends one term

kk, xx = sum(k.values()) % q, sum(x.values()) % q
print("k*gamma opened:", d)
print("shares of k*x sum to k*x:", sum(sigma.values()) % q == kk * xx % q)
print(f"R = {R}, r = {r}, h = {h}, s = {s}")
w = pow(s, -1, q)
print("DSA verification:", pow(g, h * w % q, p) * pow(X, r * w % q, p) % p % q == r)
print("sum of inverses of k-shares:", sum(pow(v, -1, q) for v in k.values()) % q,
      "| inverse of k:", pow(kk, -1, q))
```

```text id="gg18-out"
k*gamma opened: 4
shares of k*x sum to k*x: True
R = 9, r = 9, h = 2, s = 4
DSA verification: True
sum of inverses of k-shares: 6 | inverse of k: 5
```

</details>

The opened value is $\delta = k \gamma = 9 \cdot 9 = 81 \equiv 4$, and the result verifies as an ordinary DSA signature in the toy group.

> [!DEEPER] Going deeper: Paillier in three lines
> With $N = PQ$ for two large primes, encryption is $\mathrm{Enc}(m) = (1 + N)^m\, \rho^N \bmod N^2$ for a random $\rho$. Because $(1 + N)^m \equiv 1 + mN \pmod{N^2}$, a product of ciphertexts adds exponents, and $\mathrm{Enc}(a)^b$ encrypts $ab$. Decryption raises to $\lambda = \mathrm{lcm}(P - 1, Q - 1)$, which removes $\rho$, and reads $m$ off the $1 + mN$ form. The plaintext lives modulo $N$, while ECDSA needs $ab + \beta'$ modulo $q$. The two agree only when $ab + \beta'$ never wraps around $N$, which is why Bob's mask is drawn from a range far smaller than $N$ and why the real protocols prove the ranges.

<Quiz id="q5" />

## Threshold ECDSA in practice {#ecdsa-protocols}

Bitcoin used only ECDSA until its Taproot upgrade, and Ethereum accounts still sign with ECDSA, so custody services needed threshold ECDSA, and a family of protocols grew from GG18.

- **GG20.** Gennaro and Goldfeder's 2020 follow-up splits signing into a presigning phase, which does not depend on the message, and a single online round. When a party misbehaves, the others can identify it (identifiable abort).
- **CGGMP.** Ran Canetti, Gennaro, Goldfeder, Nikolaos Makriyannis and Udi Peled (CCS 2020, often called CGGMP21 after its archive version) merged this line with the CMP20 protocol of Canetti, Makriyannis and Peled. It is proved secure in the universal composability framework (a security notion that still holds when the protocol runs alongside other protocols), keeps non-interactive online signing after presigning, refreshes the shares periodically and identifies cheaters.
- **DKLs23.** Jack Doerner, Yashvanth Kondi, Eysa Lee and abhi shelat showed how to sign in three rounds using only oblivious transfer, with no Paillier encryption at all, which removes the large moduli and their proofs.

The security proofs assume that every zero-knowledge check of the protocol is carried out, and several implementations skipped some. In 2021 Dmytro Tymokhanov and Omer Shlomovits described the Alpha-Rays key-extraction attacks on implementations of the GG18 family with missing or weakened proofs. In 2023 the BitForge disclosure by Makriyannis, Oren Yomtov and Arik Galansky showed that implementations of GG18, GG20 and Lindell's 2017 protocol that never checked a peer's Paillier modulus could lose whole key shares. A malicious party chooses a modulus with small prime factors, and each MtA reply then leaks the honest party's secret modulo one of those small primes; after enough signatures, the Chinese remainder theorem assembles the whole share. A security proof describes a protocol, and an implementation that drops one of its checks is no longer that protocol.

## Generating the key without a dealer {#dkg}

Shamir sharing as described so far needs a dealer who knows $sk$, which defeats the purpose. Two ideas remove it.

**Feldman's verifiable secret sharing** (Paul Feldman, 1987) lets each party check its share. A dealer with polynomial $f(X) = a_0 + a_1 X + \dots + a_{t-1} X^{t-1}$ broadcasts the commitments $C_k = g^{a_k}$, and party $j$ accepts its share $f(j)$ only if

$$
g^{f(j)} = \prod_{k=0}^{t-1} C_k^{\,j^k} .
$$

The right side equals $g^{\sum_k a_k j^k} = g^{f(j)}$, so an honest share always passes, and a share that is not on the committed polynomial fails. The commitments reveal $g^{a_0}$, which is the public key, and nothing usable about the other coefficients as long as discrete logarithms are hard.

**Pedersen's distributed key generation** (Torben Pedersen, 1991) makes every party a dealer. Party $i$ chooses its own random polynomial $f_i$ of degree $t - 1$, broadcasts its Feldman commitments $C_{i,k} = g^{a_{i,k}}$, and sends $f_i(j)$ privately to each party $j$. Every recipient checks what it received and complains publicly about a share that fails; a dealer that cannot answer a complaint with a valid share is disqualified. Over the qualified dealers $Q$, the outputs are

$$
\begin{aligned}
pk &= \prod_{i \in Q} C_{i,0} = g^{\sum_i a_{i,0}},\\
sk_j &= \sum_{i \in Q} f_i(j).
\end{aligned}
$$

The key shares $sk_j$ lie on the polynomial $F = \sum_i f_i$, which has degree $t - 1$ and constant term $sk = \sum_i a_{i,0}$. That sum is never computed by anyone. FROST and the Schnorr threshold schemes above can use this key directly.

Take three parties with threshold 2 in the toy group, and the polynomials $f_1 = 2 + 5X$, $f_2 = 7 + 3X$ and $f_3 = 1 + 8X$ modulo 11. Figure 3 shows every share that is sent. Party 2's key share is $f_1(2) + f_2(2) + f_3(2) = 1 + 2 + 6 = 9$, and the public key is $4 \cdot 13 \cdot 2 = 104 \equiv 12 = 2^{10} \pmod{23}$, which matches the joint secret $2 + 7 + 1 = 10$ although no party adds those numbers.

![A table with one row per dealer and columns for the dealer's secret, the shares sent to parties 1, 2 and 3, and the public commitments. Dealer P1, polynomial 2 + 5X, sends 7, 1, 6 and publishes 4 and 9. Dealer P2, polynomial 7 + 3X, sends 10, 2, 5 and publishes 13 and 8. Dealer P3, polynomial 1 + 8X, sends 9, 6, 3 and publishes 2 and 3. The bottom row adds the columns modulo 11 to the key shares 4, 9 and 3; the secret column would add to 10, which nobody computes. Below, pk equals 4 times 13 times 2, which is 104 or 12 modulo 23, equal to 2 to the power 10.](figures/dkg-matrix.svg)

*Figure 3. A distributed key generation as a table. Each party learns one column and adds it up; the grey column stays split among the dealers.*

In the program, party 3 sends party 2 the value 0 instead of $f_3(2) = 6$. The check fails, since $g^0 = 1$ while $C_{3,0}\, C_{3,1}^{\,2} = 2 \cdot 3^2 = 18$, so party 2 complains and party 3 must publish the correct share.

```python title="dkg_feldman.py"
# Pedersen-style distributed key generation with Feldman commitments:
# three parties, threshold 2, toy group p = 23, q = 11, g = 2. For learning only.
import math

p, q, g = 23, 11, 2
poly = {1: [2, 5], 2: [7, 3], 3: [1, 8]}      # party i's secret f_i(X) = a0 + a1 X
f = lambda i, j: sum(a * j**e for e, a in enumerate(poly[i])) % q
C = {i: [pow(g, a, p) for a in poly[i]] for i in poly}   # broadcast commitments

def check(i, j, share):                       # g^share == prod_e C[i][e]^(j^e)
    rhs = math.prod(pow(Ce, j**e, p) for e, Ce in enumerate(C[i])) % p
    return pow(g, share, p) == rhs

sent = {(i, j): f(i, j) for i in poly for j in poly}     # private messages
sent[(3, 2)] = 0                              # party 3 cheats party 2
for (i, j), share in sent.items():
    if not check(i, j, share):
        print(f"party {j} complains: share from party {i} fails the check")
sent[(3, 2)] = f(3, 2)                        # party 3 answers with the real share
sk_j = {j: sum(sent[(i, j)] for i in poly) % q for j in poly}
pk = math.prod(C[i][0] for i in poly) % p   # pk = prod g^(a_i0)
lam1, lam2 = 2, -1 % q                        # Lagrange at 0 for {1, 2}
print("key shares:", sk_j, "| pk =", pk)
print("g^(lam1*sk_1 + lam2*sk_2) == pk:", pow(g, lam1 * sk_j[1] + lam2 * sk_j[2], p) == pk)
```

```text id="dkg-out"
party 2 complains: share from party 3 fails the check
key shares: {1: 4, 2: 9, 3: 3} | pk = 12
g^(lam1*sk_1 + lam2*sk_2) == pk: True
```

## Bias, aborts and robustness {#gjkr}

Rosario Gennaro, Stanisław Jarecki, Hugo Krawczyk and Tal Rabin showed in 1999 that Pedersen's protocol does not produce a uniformly random key. The commitments $C_{i,0}$ are broadcast in the first round, so a corrupt party sees the honest parties' contributions to $pk$ before the qualified set $Q$ is settled. By deliberately sending one bad share, it can get itself disqualified or not, and so choose between two public keys, one with its contribution and one without. Repeated over several corrupt parties, this skews the distribution of $pk$, for example to make some bit of the key more likely to be 0.

Their repair, often called the GJKR protocol, first shares every polynomial under hiding two-generator commitments $g^{a_{i,k}} h^{b_{i,k}}$, which a later chapter develops as Pedersen commitments. These reveal nothing about $g^{a_{i,0}}$. Only when $Q$ is fixed does each qualified dealer publish its Feldman values $g^{a_{i,k}}$, which the others check against the shares they already hold. In 2003 the same authors showed that the bias of the simpler protocol does not hurt the security of threshold Schnorr signatures built on it, and the FROST paper accordingly builds its key generation on Pedersen's protocol, adding a proof of knowledge of each party's constant term.

A second issue is termination. A corrupt party can let the protocol run until it has seen the honest commitments and then abort, forcing a restart in which the honest parties' earlier contributions are already public. Nothing in these protocols is **robust** for free: when one party stops answering, the others must identify it, exclude it and run again.

<Quiz id="q6" />

## Multi-signatures and the rogue key {#multisig}

A **multi-signature** is produced by all $n$ signers on one common message, and the verifier checks it against a single aggregate key. It differs from a threshold signature, where any $t$ of $n$ suffice, and from an aggregate signature such as [BLS aggregation](/pairings-and-bls-signatures), where different signers sign different messages. Schnorr multi-signatures serve $n$-of-$n$ spending policies in Bitcoin, such as the two ends of a payment channel, and the federations that run some sidechains.

The naive scheme multiplies everything. Each signer has $pk_i = g^{sk_i}$ and picks a nonce $k_i$, and

$$
\begin{aligned}
pk_{agg} &= \textstyle\prod_i pk_i, \qquad R = \prod_i R_i,\\
c &= H(R, m, pk_{agg}), \qquad s_i = k_i + c\, sk_i ,
\end{aligned}
$$

with signature $(R, \sum_i s_i)$. It passes ordinary Schnorr verification, because $g^{\sum s_i} = \prod_i g^{k_i} g^{c\, sk_i} = R \cdot pk_{agg}^{\,c}$.

**The rogue-key attack.** Mallory announces her key after seeing Alice's. In the toy group, Alice's key is $pk_A = 2^7 = 13$. Mallory picks $t = 4$ and publishes $pk_M = g^4 \cdot pk_A^{-1}$. Since $13 \cdot 16 = 208 = 9 \cdot 23 + 1$, the inverse of 13 is 16, so $pk_M = 16 \cdot 16 = 256 \equiv 3$. The aggregate key is $13 \cdot 3 = 39 \equiv 16 = g^4$, and Mallory alone knows its discrete logarithm, 4. She can sign for the pair without Alice. One defence makes each signer prove knowledge of its secret key when the key is registered. The [Schnorr chapter](/schnorr-dsa-and-ecdsa#musig) ran this attack on secp256k1 and introduced the other defence, MuSig.

**MuSig** (Gregory Maxwell, Andrew Poelstra, Yannick Seurin and Pieter Wuille, journal version 2019) weights each key by a hash of the whole key list $L = (pk_1, \dots, pk_n)$:

$$
\begin{aligned}
a_i &= H_{agg}(L, pk_i), \qquad pk_{agg} = \textstyle\prod_i pk_i^{\,a_i},\\
s_i &= k_i + c \cdot a_i \cdot sk_i .
\end{aligned}
$$

Mallory's key now enters every coefficient through $L$, so any candidate key she tries changes all the $a_i$, and she cannot solve for one that cancels Alice's. The paper's main contribution is a proof in the **plain public-key model**: signers need no proofs of possession or key registration, only their public keys. The proof uses the general forking lemma of Mihir Bellare and Gregory Neven (2006).

**Why MuSig has three rounds.** The first version of MuSig, posted in January 2018, had two rounds: exchange nonces, then partial signatures. Its proof was flawed. Manu Drijvers and six co-authors showed at IEEE S&P 2019 that schemes of this shape fall to an attacker who opens many signing sessions with an honest signer at once. The attacker sees all the honest nonces first, then chooses its own so that a combination of the honest partial signatures becomes a signature on a message the honest signer never saw. Finding that combination is an instance of David Wagner's generalised birthday problem (2002), which his $k$-list algorithm solves in sub-exponential time. The revised MuSig adds a first round in which each signer publishes a hash commitment to $R_i$, so nobody can choose a nonce after seeing the others'.

> [!DEEPER] Going deeper: the ROS problem
> In $\ell$ concurrent sessions the attacker receives honest responses $s_j = k_j + c_j\, a\, sk$ for challenges $c_j$ that it influences through its own nonces. It wants coefficients $\rho_j$ with $\sum_j \rho_j c_j = c^*$, the challenge of a forgery whose nonce is $\prod_j R_j^{\rho_j}$; then $\sum_j \rho_j s_j$ is a valid response for it. Requiring the $c_j$, which are hash outputs, to satisfy such a linear relation is the ROS problem (Random inhomogeneities in an Overdetermined Solvable system of linear equations). Wagner's algorithm solves it in sub-exponential time. Fabrice Benhamouda, Tancrède Lepoint, Julian Loss, Michele Orrù and Mariana Raykova (EUROCRYPT 2021) found a polynomial-time solution once the number of sessions exceeds the bit length of $q$, which also breaks blind Schnorr signatures. Two nonces per signer, as in the next section, make every challenge depend on every nonce in a way the attacker cannot fit.

<Quiz id="q7" />

## MuSig2: two nonces, two rounds {#musig2}

Three rounds are awkward in practice: every signer must keep state across them, and each round costs a network round trip between devices that may be far apart. Jonas Nick, Tim Ruffing and Seurin (CRYPTO 2021) showed that two rounds suffice if each signer sends two nonces.

In MuSig2 each signer $i$ sends two nonces, $R_{i,1} = g^{k_{i,1}}$ and $R_{i,2} = g^{k_{i,2}}$. With the aggregate nonces $R_1 = \prod_i R_{i,1}$ and $R_2 = \prod_i R_{i,2}$,

$$
\begin{aligned}
b &= H_{non}(R_1, R_2, pk_{agg}, m),\\
R &= R_1 \cdot R_2^{\,b}, \qquad c = H(R, pk_{agg}, m),\\
s_i &= k_{i,1} + b\, k_{i,2} + c\, a_i\, sk_i .
\end{aligned}
$$

Each signer's effective nonce, $k_{i,1} + b\,k_{i,2}$, now depends on the message and on every published nonce through $b$. An attacker who changes its own nonces to steer one session's challenge also changes $b$, and with it the effective nonces of the honest signers, so the linear combinations behind Wagner's attack stop lining up. The same coefficient $b$ is shared by all signers, and BIP 327 computes it from the two aggregate nonces, the aggregate key and the message.

The first round does not involve the message, so signers can exchange nonces ahead of time and sign later in one round, provided they handle the stored nonces with care. A stored nonce pair must be used once and then destroyed: if a signer reuses the pair, the attacker can vary its own nonces across three sessions to get three different pairs $(b, c)$, and three linear equations in the three unknowns $k_{i,1}$, $k_{i,2}$ and $sk_i$ give away the key. Restoring a device from a backup that contains used nonces has the same effect.

The security proof of MuSig2 with $\nu = 2$ nonces per signer treats the adversary as algebraic (the algebraic group model) and the hash as ideal (the random oracle model), and it reduces forgery to the **algebraic one-more discrete logarithm** (AOMDL) problem. The assumption is that an algebraic adversary that receives $\ell + 1$ random group elements, and may ask for the discrete logarithms of $\ell$ elements of its choice, cannot output the discrete logarithms of all $\ell + 1$. A proof in the random oracle model alone needs $\nu = 4$. BIP 327 specifies MuSig2 for the keys and signatures of BIP 340 on secp256k1. Its output is an ordinary BIP 340 signature, so spending a Taproot output (BIP 341) controlled by three people looks on chain like any single-key spend.

![Three rows of boxes, one per round. MuSig: commit to R_i, reveal R_i, send s_i. MuSig2: send R_i,1 and R_i,2, which can happen before the message, then send s_i. FROST: send D_i and E_i before the message, then, once m and the signer set S are fixed, send z_i. A note says each ends in one ordinary Schnorr signature.](figures/signing-rounds.svg)

*Figure 4. MuSig's commitment round disappears in MuSig2 and FROST, which send two nonces instead and can run their first round before the message exists.*

The program signs with three keys on secp256k1, writing the group additively as curves usually are: $g^k$ becomes $kG$ and a product of points becomes a sum. It uses a plain Schnorr challenge rather than the x-only encoding of BIP 340, which would add detail without changing the idea. The curve arithmetic sits in a small helper module, shown after the output.

```python title="musig2.py"
# MuSig2 with three signers on secp256k1, with a plain Schnorr challenge
# c = H(R, X, m) instead of BIP 340's encoding. For learning only.
import hashlib, random
from secp import G, N, add, mul, enc, total

def H(tag, *parts):                       # domain-separated hash, mod N
    return int.from_bytes(hashlib.sha256(tag + b"".join(parts)).digest(), "big") % N

rng = random.Random(58)                   # fixed seed so the output repeats
sk = [rng.randrange(1, N) for _ in range(3)]
pk = [mul(x, G) for x in sk]
L = b"".join(map(enc, pk))
a = [H(b"agg", L, enc(P)) for P in pk]    # a_i depends on the whole list L
X = total(mul(ai, P) for ai, P in zip(a, pk))
# Round 1, before the message is known: each signer publishes two nonces
k = [(rng.randrange(1, N), rng.randrange(1, N)) for _ in range(3)]
R1, R2 = total(mul(k1, G) for k1, _ in k), total(mul(k2, G) for _, k2 in k)
m = b"spend 1 coin from the shared wallet"
b = H(b"noncecoef", enc(R1), enc(R2), enc(X), m)
R = add(R1, mul(b, R2))                   # the signing nonce R = R1 + b R2
c = H(b"chal", enc(R), enc(X), m)
# Round 2: signer i sends s_i = k_i1 + b k_i2 + c a_i sk_i; anyone adds them
s = sum(k1 + b * k2 + c * ai * x for (k1, k2), ai, x in zip(k, a, sk)) % N
print("signature (R, s) verifies under X:", mul(s, G) == add(R, mul(c, X)))
print("X equals the plain sum of the keys:", X == total(pk))
```

```text id="musig2-out"
signature (R, s) verifies under X: True
X equals the plain sum of the keys: False
```

<details><summary>Full program: the secp256k1 helper used by the MuSig2 and FROST programs</summary>

```python title="secp.py"
# secp256k1 in affine coordinates: just enough for the chapter's toys.
# Points are (x, y) tuples and None is the point at infinity.
# For learning only; real systems use a vetted, constant-time library.
P = 2**256 - 2**32 - 977
N = 0xFFFFFFFFFFFFFFFFFFFFFFFFFFFFFFFEBAAEDCE6AF48A03BBFD25E8CD0364141
G = (int("79BE667EF9DCBBAC55A06295CE870B07029BFCDB2DCE28D959F2815B16F81798", 16),
     int("483ADA7726A3C4655DA4FBFC0E1108A8FD17B448A68554199C47D08FFB10D4B8", 16))

def add(A, B):
    if A is None: return B
    if B is None: return A
    if A[0] == B[0] and (A[1] + B[1]) % P == 0: return None
    if A == B: lam = 3 * A[0] * A[0] * pow(2 * A[1], -1, P)
    else: lam = (B[1] - A[1]) * pow(B[0] - A[0], -1, P)
    x = (lam * lam - A[0] - B[0]) % P
    return x, (lam * (A[0] - x) - A[1]) % P

def mul(k, A):                       # double-and-add, left to right
    R = None
    for bit in bin(k % N)[2:]:
        R = add(R, R)
        if bit == "1": R = add(R, A)
    return R

def total(points):                   # the sum of a list of points
    out = None
    for A in points:
        out = add(out, A)
    return out

def enc(A):                          # 33-byte compressed SEC1 encoding
    return bytes([2 + A[1] % 2]) + A[0].to_bytes(32, "big")

if __name__ == "__main__":           # self-test: G is on the curve, N*G = O
    print("G on curve:", (G[1]**2 - G[0]**3 - 7) % P == 0)
    print("(N-1)*G = -G, so N*G = O:", mul(N - 1, G) == (G[0], P - G[1]))
    bip340_key0 = "f9308a019258c31049344f85f89d5229b531c845836f99b08601f113bce036f9"
    print("3G matches BIP 340 vector 0:", enc(mul(3, G))[1:].hex() == bip340_key0)
```

```text id="secp-out"
G on curve: True
(N-1)*G = -G, so N*G = O: True
3G matches BIP 340 vector 0: True
```

</details>

## FROST: two-round threshold Schnorr {#frost}

FROST (Flexible Round-Optimized Schnorr Threshold signatures), by Chelsea Komlo and Ian Goldberg, brings the two-nonce idea to $(t, n)$ thresholds. The key is Shamir-shared, from a distributed key generation or a trusted dealer, and a verifier sees a plain Schnorr signature under the fixed group key $pk$. FROST and MuSig2 reached the two-nonce design independently; their archive versions appeared in July and October 2020.

A **coordinator** relays messages and sees no secret. It may be one of the signers.

1. **Commit.** Each participant $i$ picks two fresh nonces $d_i, e_i$ and publishes $D_i = g^{d_i}$ and $E_i = g^{e_i}$. This round can run ahead of time.
2. **Sign.** The coordinator picks the message $m$ and a signer set $S$ of at least $t$ participants, and sends everyone the list $B$ of commitments $(j, D_j, E_j)$ for $j \in S$. Each signer computes

$$
\begin{aligned}
\rho_j &= H_1(j, m, B) \quad \text{for every } j \in S,\\
R &= \textstyle\prod_{j \in S} D_j\, E_j^{\,\rho_j}, \qquad c = H_2(R, pk, m),\\
z_i &= d_i + e_i\, \rho_i + \lambda_i\, c\, sk_i ,
\end{aligned}
$$

and returns $z_i$. The signature is $(R, z)$ with $z = \sum_{i \in S} z_i$.

The **binding factor** $\rho_i$ differs from MuSig2's single $b$: each participant gets its own, computed from its identifier, the message and the whole commitment list (RFC 9591 also hashes in $pk$). A commitment pair is thereby tied to one message and one signer set, and cannot be recycled into another session. The set $S$ is fixed before the second round because $\lambda_i$ depends on it, and $B$ records it.

The coordinator can check each share before adding it. With the public key shares $pk_i = g^{sk_i}$ from key generation, an honest $z_i$ satisfies $g^{z_i} = D_i E_i^{\rho_i} \cdot pk_i^{\,c\lambda_i}$, so a signer who sends garbage is identified. FROST is not robust, though: a missing or bad share makes that signing attempt fail, and the group must try again without that signer.

The Crypto Forum Research Group of the IRTF published FROST as RFC 9591 in June 2024, as an Informational document. It defines five ciphersuites: FROST(Ed25519, SHA-512), FROST(ristretto255, SHA-512), FROST(Ed448, SHAKE256), FROST(P-256, SHA-256) and FROST(secp256k1, SHA-256). The Ed25519 and Ed448 suites produce signatures that a standard EdDSA verifier accepts. Unlike EdDSA, FROST draws its nonces at random. With nonces derived deterministically from the message, a co-signer could run several sessions on the same message, changing its own commitments each time. The honest signer would answer with the same pair $(d_i, e_i)$ but different binding factors and challenges, and three such responses are three linear equations in $d_i$, $e_i$ and the key share $sk_i$, which give the share away. The Zcash Foundation maintains FROST implementations, including a re-randomised variant for Zcash's shielded spends.

The program implements the secp256k1 suite and reproduces the RFC's own test vector, in which signers 1 and 3 of a 2-of-3 group sign the message "test". Its core is the second round:

```python id="frost-round2"
def round2(S, com, pk, msg, nonce, share):
    coms = b"".join(ser(i) + enc(com[i][0]) + enc(com[i][1]) for i in S)
    pre = enc(pk) + sha(CTX + b"msg" + msg) + sha(CTX + b"com" + coms)
    rho = {i: h2f(pre + ser(i), b"rho") for i in S}     # binding factors
    R = None
    for i in S:                                          # R = sum D_i + rho_i E_i
        R = add(R, add(com[i][0], mul(rho[i], com[i][1])))
    c = h2f(enc(R) + enc(pk) + msg, b"chal")             # Schnorr challenge
    z = {i: (nonce[i][0] + nonce[i][1] * rho[i]
             + lagrange(i, S) * share[i] * c) % N for i in S}
    return rho, R, c, z
```

```text id="frost-out"
group public key matches: True
shares f(1), f(3) match: True
nonces from H3 match: True
commitments match: True
binding factors match: True
signature shares match: True
signature matches: True
z*G == R + c*PK: True
lambda_1 = 3/2 and lambda_3 = -1/2 mod n: True
bytes per signer: round 1 = 66, round 2 = 32
signature length: 65 bytes
```

<details><summary>Full program: FROST(secp256k1, SHA-256) against the RFC 9591 test vector</summary>

```python title="frost.py"
# FROST(secp256k1, SHA-256) as RFC 9591 specifies it, checked against the
# RFC's test vector (Appendix E.5): threshold 2 of 3, signers 1 and 3.
# For learning only; real systems use a vetted library.
import hashlib
from secp import G, N, add, mul, enc

CTX = b"FROST-secp256k1-SHA256-v1"
sha = lambda b: hashlib.sha256(b).digest()
ser = lambda x: x.to_bytes(32, "big")            # SerializeScalar
num = lambda h: int(h, 16)

def h2f(msg, tag):                    # hash_to_field with expand_message_xmd, L = 48
    dst = CTX + tag
    dst += bytes([len(dst)])
    b0 = sha(bytes(64) + msg + (48).to_bytes(2, "big") + b"\0" + dst)
    b1 = sha(b0 + b"\1" + dst)
    b2 = sha(bytes(x ^ y for x, y in zip(b0, b1)) + b"\2" + dst)
    return int.from_bytes((b1 + b2)[:48], "big") % N

def lagrange(i, S):                   # lambda_i for the signer set S, at x = 0
    top = bot = 1
    for j in S:
        if j != i:
            top, bot = top * j % N, bot * (j - i) % N
    return top * pow(bot, -1, N) % N

def round2(S, com, pk, msg, nonce, share):
    coms = b"".join(ser(i) + enc(com[i][0]) + enc(com[i][1]) for i in S)
    pre = enc(pk) + sha(CTX + b"msg" + msg) + sha(CTX + b"com" + coms)
    rho = {i: h2f(pre + ser(i), b"rho") for i in S}     # binding factors
    R = None
    for i in S:                                          # R = sum D_i + rho_i E_i
        R = add(R, add(com[i][0], mul(rho[i], com[i][1])))
    c = h2f(enc(R) + enc(pk) + msg, b"chal")             # Schnorr challenge
    z = {i: (nonce[i][0] + nonce[i][1] * rho[i]
             + lagrange(i, S) * share[i] * c) % N for i in S}
    return rho, R, c, z

TV = {  # RFC 9591, Appendix E.5
    "sk": "0d004150d27c3bf2a42f312683d35fac7394b1e9e318249c1bfe7f0795a83114",
    "pk": "02f37c34b66ced1fb51c34a90bdae006901f10625cc06c4f64663b0eae87d87b4f",
    "a1": "fbf85eadae3058ea14f19148bb72b45e4399c0b16028acaf0395c9b03c823579",
    "share1": "08f89ffe80ac94dcb920c26f3f46140bfc7f95b493f8310f5fc1ea2b01f4254c",
    "share3": "00e95d59dd0d46b0e303e500b62b7ccb0e555d49f5b849f5e748c071da8c0dbc",
    "rand1": ("7ea5ed09af19f6ff21040c07ec2d2adbd35b759da5a401d4c99dd26b82391cb2",
              "47acab018f116020c10cb9b9abdc7ac10aae1b48ca6e36dc15acb6ec9be5cdc5"),
    "rand3": ("e6cc56ccbd0502b3f6f831d91e2ebd01c4de0479e0191b66895a4ffd9b68d544",
              "7203d55eb82a5ca0d7d83674541ab55f6e76f1b85391d2c13706a89a064fd5b9"),
    "nonce1": ("841d3a6450d7580b4da83c8e618414d0f024391f2aeb511d7579224420aa81f0",
               "8d2624f532af631377f33cf44b5ac5f849067cae2eacb88680a31e77c79b5a80"),
    "nonce3": ("2b19b13f193f4ce83a399362a90cdc1e0ddcd83e57089a7af0bdca71d47869b2",
               "7a443bde83dc63ef52dda354005225ba0e553243402a4705ce28ffaafe0f5b98"),
    "com1": ("03c699af97d26bb4d3f05232ec5e1938c12f1e6ae97643c8f8f11c9820303f1904",
             "02fa2aaccd51b948c9dc1a325d77226e98a5a3fe65fe9ba213761a60123040a45e"),
    "com3": ("03077507ba327fc074d2793955ef3410ee3f03b82b4cdc2370f71d865beb926ef6",
             "02ad53031ddfbbacfc5fbda3d3b0c2445c8e3e99cbc4ca2db2aa283fa68525b135"),
    "rho1": "3e08fe561e075c653cbfd46908a10e7637c70c74f0a77d5fd45d1a750c739ec6",
    "rho3": "93f79041bb3fd266105be251adaeb5fd7f8b104fb554a4ba9a0becea48ddbfd7",
    "z1": "c4fce1775a1e141fb579944166eab0d65eefe7b98d480a569bbbfcb14f91c197",
    "z3": "0160fd0d388932f4826d2ebcd6b9eaba734f7c71cf25b4279a4ca2581e47b18d",
    "sig": "0205b6d04d3774c8929413e3c76024d54149c372d57aae62574ed74319b5ea14"
           "d0c65dde8492a7471437e6c2fe3da49b90d23f642b5c6dbe7e36089f096dd97324",
}
S, msg = [1, 3], b"test"
sk, a1 = num(TV["sk"]), num(TV["a1"])
pk = mul(sk, G)
share = {i: (sk + a1 * i) % N for i in S}                # f(i) = sk + a1*i
nonce = {i: tuple(h2f(bytes.fromhex(r) + ser(share[i]), b"nonce")
                  for r in TV[f"rand{i}"]) for i in S}   # H3(random || share)
com = {i: (mul(nonce[i][0], G), mul(nonce[i][1], G)) for i in S}
rho, R, c, z = round2(S, com, pk, msg, nonce, share)
sig = enc(R) + ser(sum(z.values()) % N)

print("group public key matches:", enc(pk).hex() == TV["pk"])
print("shares f(1), f(3) match:", all(share[i] == num(TV[f"share{i}"]) for i in S))
print("nonces from H3 match:",
      all(nonce[i] == tuple(map(num, TV[f"nonce{i}"])) for i in S))
print("commitments match:",
      all(tuple(enc(P).hex() for P in com[i]) == TV[f"com{i}"] for i in S))
print("binding factors match:", all(rho[i] == num(TV[f"rho{i}"]) for i in S))
print("signature shares match:", all(z[i] == num(TV[f"z{i}"]) for i in S))
print("signature matches:", sig.hex() == TV["sig"])
print("z*G == R + c*PK:", mul(sum(z.values()), G) == add(R, mul(c, pk)))
print("lambda_1 = 3/2 and lambda_3 = -1/2 mod n:",
      lagrange(1, S) == 3 * pow(2, -1, N) % N and lagrange(3, S) == -pow(2, -1, N) % N)
print(f"bytes per signer: round 1 = {2 * len(enc(G))}, round 2 = {len(ser(1))}")
print("signature length:", len(sig), "bytes")
```

</details>

Every intermediate value matches the RFC: shares, nonces, commitments, binding factors, signature shares and the 65-byte signature. The Lagrange coefficients are $3/2$ and $-1/2$, the same fractions that gave 7 and 5 modulo 11 in the toy example. On the wire a signer sends 66 bytes in the first round (two compressed points) and 32 bytes in the second (one scalar), about 100 bytes per signer for each signature.

<Quiz id="q8" />

## A last exercise: catching a bad share {#exercise}

Return to the toy threshold example: signers 1 and 3, key shares $sk_1 = 5$ and $sk_3 = 9$, nonce commitments $R_1 = 6$ and $R_3 = 18$, challenge $c = 4$, in the group $p = 23$, $q = 11$, $g = 2$. The coordinator receives $s_1 = 7$ and $s_3 = 2$. Check each share against the public values, decide which signer misbehaved, and say whether the combined signature would verify.

> [!SOLUTION] Show solution
> 1. The public key shares are $pk_1 = 2^5 = 32 \equiv 9$ and $pk_3 = 2^9 = 512 \equiv 6$.
> 2. An honest share satisfies $g^{s_i} = R_i \cdot pk_i^{\,c}$, because $s_i = k_i + c\, sk_i$.
> 3. Signer 1: $g^7 = 128 \equiv 13$. On the right, $9^2 = 81 \equiv 12$ and $9^4 \equiv 12^2 = 144 \equiv 6$, so $R_1 \cdot pk_1^4 = 6 \cdot 6 = 36 \equiv 13$. The share is good.
> 4. Signer 3: $g^2 = 4$. On the right, $6^2 = 36 \equiv 13$ and $6^4 \equiv 13^2 = 169 \equiv 8$, so $R_3 \cdot pk_3^4 = 18 \cdot 8 = 144 \equiv 6$. Since $4 \ne 6$, signer 3 misbehaved. Its honest share was 9, and $g^9 \equiv 6$.
> 5. The combination would be
>
>    $$
>    s = 7 \cdot 7 + 5 \cdot 2 = 59 \equiv 4,
>    $$
>
>    and $g^4 = 16$ differs from $R \cdot pk^c = 18$, so the signature would be rejected. Checking each share first tells the coordinator whom to exclude.

The [next chapter](/blind-ring-group-and-adaptor-signatures) uses the same linearity of Schnorr signatures for other purposes: to sign without seeing the message, to sign on behalf of a group without saying who signed, and to lock a signature to a secret.
