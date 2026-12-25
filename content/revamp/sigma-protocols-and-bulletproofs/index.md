---
title: "Sigma Protocols, Range Proofs and Bulletproofs"
slug: "sigma-protocols-and-bulletproofs"
date: "2026-12-24"
updated: "2026-12-24"
description: "The common shape behind Schnorr's protocol and its relatives, how to combine proofs with AND and OR, ring signatures, Chaum-Pedersen and Guillou-Quisquater, and how range proofs keep hidden amounts honest, from one OR proof per bit to the logarithmic-size Bulletproofs."
tags: [cryptography, zero-knowledge, sigma-protocols, or-proofs, ring-signatures, chaum-pedersen, guillou-quisquater, range-proofs, bulletproofs, inner-product-argument]
series: "cryptography"
series_order: 61
teaches: [crypto-sigma-protocol-definition, crypto-public-coin, crypto-sigma-knowledge-error, crypto-schnorr-shvzk-proof, crypto-and-composition, crypto-or-composition, crypto-ring-signature-from-or, crypto-chaum-pedersen, crypto-guillou-quisquater, crypto-range-proofs, crypto-bit-decomposition-range-proof, crypto-bulletproofs, crypto-inner-product-argument, crypto-range-proof-aggregation]
mentions: [sigma-protocols, schnorr-identification, fiat-shamir-transform, crypto-proofs-of-knowledge, crypto-zk-simulator, pedersen-commitments, crypto-vector-pedersen, crypto-confidential-amounts, ring-signatures, crypto-rsa-assumption, elgamal-encryption, verifiable-random-functions, crypto-snarks]
prerequisites: [commitments-and-zero-knowledge-proofs, schnorr-dsa-and-ecdsa, rsa, blind-ring-group-and-adaptor-signatures]
merged_from: []
---

Schnorr's protocol and the graph-isomorphism proof look different, but they move in the same three steps: a commitment from the prover, a random challenge from the verifier, and an answer from the prover. Protocols with this shape are called sigma protocols. Once the shape is written down precisely, proofs can be combined like logical formulas: two statements at once, or one of two without saying which. The OR combination alone gives ring signatures, and with Pedersen commitments it gives range proofs, which show that a hidden amount of money is not secretly negative.

The first half of the chapter defines sigma protocols, proves what they guarantee and builds the standard combinations, ending with two classic protocols, one for equal discrete logarithms and one in an RSA group. The second half turns to range proofs, from the simple version with one OR proof per bit to Bulletproofs, whose size grows with the logarithm of the number of bits.

**Prerequisites:** [Schnorr's protocol as a zero-knowledge proof](/commitments-and-zero-knowledge-proofs#schnorr), [proofs of knowledge](/commitments-and-zero-knowledge-proofs#proof-of-knowledge), [Fiat-Shamir](/commitments-and-zero-knowledge-proofs#fiat-shamir), [Pedersen commitments](/commitments-and-zero-knowledge-proofs#pedersen) and [adding hidden amounts](/commitments-and-zero-knowledge-proofs#homomorphism).

## The common shape of a sigma protocol {#definition}

A zero-knowledge proof is always about a statement $x$ and a secret $w$ that makes it true. The set of valid pairs is a **relation** $R$. For Schnorr's protocol, $R$ holds the pairs $(y, x)$ with $y = g^x$; for graph isomorphism, the pairs $((G_1, G_2), \pi)$ where the relabelling $\pi$ turns $G_1$ into $G_2$. The **language** $L_R$ is the set of statements that have at least one witness.

> [!DEFINITION] Sigma protocol
> Let $R \subseteq X \times W$ be a relation and $L_R = \{x : \exists w,\ (x, w) \in R\}$. A sigma protocol for $R$ is a three-move protocol between a prover $P(x, w)$ and a verifier $V(x)$:
> 1. $P$ sends a first message $a$.
> 2. $V$ sends a challenge $e$ drawn uniformly from a set of size $N$, for example all $t$-bit strings.
> 3. $P$ sends a response $z$.
>
> $V$ accepts if a fixed, deterministic predicate $\phi(x, a, e, z)$ holds. The protocol must have three properties:
> - **Completeness:** if $(x, w) \in R$, an honest prover is accepted with probability 1.
> - **Special soundness:** there is an efficient extractor $\mathcal{E}$ that computes a $w$ with $(x, w) \in R$ from any pair of accepting transcripts $(a, e, z)$ and $(a, e', z')$ that share the first message and have $e \ne e'$.
> - **Special honest-verifier zero knowledge (SHVZK):** there is an efficient simulator $\mathcal{S}$ that, given $x$ and any challenge $e$, outputs an accepting $(a, e, z)$ distributed exactly like (or indistinguishably from) a real transcript with that challenge.

The verifier's only move is to toss coins and show them. A protocol with this property is called **public-coin**: the verifier keeps no secret and makes no decision until the end, and its decision depends only on the public transcript. Public coins are what make [Fiat-Shamir](/commitments-and-zero-knowledge-proofs#fiat-shamir) possible, since a hash of the first message can play the coin-tossing verifier. A protocol in which the verifier sends an encrypted challenge and later uses its key is not public-coin.

The word "special" carries weight in both properties. Ordinary soundness says a cheater is caught with good probability; special soundness says something stronger and more useful, that answering two different challenges for one $a$ reveals the witness. Plain honest-verifier zero knowledge asks only for a simulator whose transcripts carry a random challenge; the special version must accept any challenge handed to it in advance, which is exactly what the combinations below require. Both words "honest-verifier" matter. SHVZK covers only a verifier that follows the protocol and draws $e$ uniformly at random, independently of $a$. A malicious verifier may choose $e$ as a function of $a$, and the simulator, which must pick $e$ before it computes $a$, cannot reproduce such transcripts. Zero knowledge against every verifier needs extra work, for example having the verifier commit to its challenge first. Fiat-Shamir sidesteps the question by letting a hash choose $e$.

Damgård's lecture notes on sigma protocols and Cramer's thesis made this abstraction standard, and it is the most widely used way to build interactive zero-knowledge proofs.

## Prover, simulator and extractor {#three-roles}

The three properties are easiest to remember as three ways of producing a transcript $(a, e, z)$, each of which fixes two of the three parts and lets the third follow.

![Three rows of three boxes labelled a, e and z. Row one, the honest prover, who knows w: it picks a first, receives e from the verifier, and computes z from w. Row two, the simulator, who knows only the statement: it picks e and z, then solves the verification equation for a. Row three, the extractor: it holds one a and two challenge-response pairs e, z and e prime, z prime, and outputs w.](figures/three-roles.svg)

*Figure 1. Three ways to produce an accepting transcript. Shaded boxes are the two parts the role fixes; the white box is computed from them or arrives from the verifier.*

- The **honest prover** chooses $a$ first, receives $e$, and computes $z$ with the help of the witness.
- The **simulator** has no witness. It chooses $e$ and $z$ and solves the verification equation for $a$.
- The **extractor** keeps one $a$ and obtains two answers $(e, z)$ and $(e', z')$ to it, which special soundness turns into $w$.

The simulator shows that the transcript teaches the verifier nothing it could not have produced itself. The extractor shows that anyone able to answer more than one challenge must know $w$. A cheating prover without $w$ can therefore answer at most one challenge for each first message, which bounds its success.

> [!THEOREM] Knowledge error
> A sigma protocol whose challenge set has $N$ elements is a proof of knowledge with knowledge error $1/N$: if a prover convinces the verifier with probability $\varepsilon > 1/N$, then rewinding it yields a witness in expected time proportional to $1/(\varepsilon - 1/N)$.

For Schnorr's protocol with challenges in $\mathbb{Z}_q$, the knowledge error is $1/q$, which is negligible for a 256-bit group. A protocol with one-bit challenges, such as graph isomorphism, has knowledge error $1/2$ per round and must be repeated: $k$ independent rounds bring it down to $2^{-k}$.

> [!DEEPER] Going deeper: why rewinding works
> Run the prover until it sends $a$, give it a random $e$, and see whether it answers correctly. If it does, rewind it to just after $a$ and try a fresh random $e'$. Suppose a fraction $\varepsilon_a$ of the challenges can be answered after the first message $a$. The second attempt succeeds with a challenge different from the first with probability at least $\varepsilon_a - 1/N$, because at most one success can be the repeat $e' = e$. Averaging over $a$ and repeating the whole procedure until it works gives a witness after an expected number of tries of order $1/(\varepsilon - 1/N)$. A prover with $\varepsilon \le 1/N$ may simply have guessed the challenge, and nothing can be extracted from it. Damgård's notes give the careful version of this argument.

Schnorr's protocol meets the zero-knowledge requirement perfectly. In the toy subgroup of order 11 modulo 23 the [previous chapter](/commitments-and-zero-knowledge-proofs#schnorr) compared all 121 real transcripts with all 121 simulated ones and found the same set. The general argument is short.

> [!PROOF]
> Fix the statement $y = g^x$ and a challenge $e$. In a real run, $k$ is uniform in $\mathbb{Z}_q$, so $z = k + e x \bmod q$ is uniform too, because adding the constant $e x$ is a bijection of $\mathbb{Z}_q$. The first message is then determined by $z$, since $a = g^k = g^{z - e x} = g^z y^{-e}$. The simulator picks $z$ uniformly and sets $a = g^z y^{-e}$. Both procedures give a uniform $z$ and the same function of it for $a$, so the two distributions of $(a, e, z)$ are identical.

<Quiz id="q1" />

<Quiz id="q2" />

## Proving two statements at once {#and}

Suppose Alice wants to show that she knows the logarithms of two public values, $y_1 = g^{x_1}$ and $y_2 = g^{x_2}$, for example the keys of two accounts she controls. Running two Schnorr proofs side by side with one shared challenge does it.

> [!DEFINITION] AND composition
> Given sigma protocols for $R_1$ and $R_2$ with the same challenge set, the prover sends $a = (a_1, a_2)$, the verifier sends one challenge $e$, the prover answers $z = (z_1, z_2)$, and the verifier accepts if both $\phi_1(x_1, a_1, e, z_1)$ and $\phi_2(x_2, a_2, e, z_2)$ hold.

Both properties carry over. Two accepting transcripts with the same $a$ and $e \ne e'$ contain a pair of transcripts for each sub-protocol with the same first message and different challenges, so the two extractors give $w_1$ and $w_2$. The simulator runs both sub-simulators on the same $e$. The knowledge error stays $1/N$, and the cost is the sum of the two protocols.

## Proving one of two statements {#or}

The OR combination takes more thought and gives more. The prover wants to show that it knows $x_1$ with $y_1 = g^{x_1}$ **or** $x_2$ with $y_2 = g^{x_2}$, without revealing which. Cramer, Damgård and Schoenmakers found the construction in 1994, and it rests entirely on the simulator: a sigma-protocol transcript can be faked whenever the challenge is known in advance.

Say the prover knows $x_1$. It fakes branch 2 and runs branch 1 honestly, and the verifier lets it choose one of the two sub-challenges but not both.

1. **Simulate branch 2.** Pick $e_2$ and $z_2$ at random and compute $a_2 = g^{z_2} y_2^{-e_2}$.
2. **Commit honestly in branch 1.** Pick $k$ and compute $a_1 = g^k$. Send $(a_1, a_2)$.
3. **Challenge.** The verifier sends a random $t$-bit $e$.
4. **Split the challenge.** Set $e_1 = e \oplus e_2$ and answer honestly, $z_1 = k + e_1 x_1 \bmod q$. Send $(e_1, e_2, z_1, z_2)$.
5. **Verify.** Accept if $e_1 \oplus e_2 = e$ and both Schnorr checks pass: $g^{z_1} = a_1 y_1^{e_1}$ and $g^{z_2} = a_2 y_2^{e_2}$.

Addition modulo $q$ works as well as XOR for the split. Either way, the prover controls one sub-challenge and the verifier's $e$ fixes the other.

![A message diagram between a prover on the left, who knows x1, and a verifier on the right. Before any message, the prover picks e2 and z2 and computes a2 equals g to the z2 times y2 to the minus e2 for branch 2, which is simulated, and picks k with a1 equals g to the k for branch 1, which is honest. Arrow right: a1, a2. Arrow left: the challenge e. The prover sets e1 equals e XOR e2 and z1 equals k plus e1 x1. Arrow right: e1, e2, z1, z2. The verifier checks that e1 XOR e2 equals e and both Schnorr equations.](figures/or-proof.svg)

*Figure 2. The OR proof. Branch 2 is simulated before the challenge arrives; branch 1 takes whatever part of the challenge is left.*

The three properties follow from the sub-protocols.

- **Completeness.** Branch 2 passes by construction, and branch 1 is an honest Schnorr answer.
- **Special soundness.** Take two accepting transcripts with the same $(a_1, a_2)$ and $e \ne e'$. Since $e_1 \oplus e_2 \ne e_1' \oplus e_2'$, at least one branch has two different sub-challenges for the same first message, and the Schnorr extractor applied to that branch gives $x_1$ or $x_2$.
- **SHVZK.** Given $e$, the simulator picks $e_2$, sets $e_1 = e \oplus e_2$ and simulates both branches.

Two shortcuts break the protocol. If the prover had to use the full $e$ in both branches, it could not answer branch 2, which it committed to before seeing $e$, and completeness fails. If it could choose $e_1$ and $e_2$ freely with no link to $e$, it could simulate both branches without knowing anything, and soundness fails.

Here is a run in the subgroup of order 11 modulo 23 generated by 4, with 3-bit challenges. The prover knows $x_1 = 7$ for $y_1 = 8$ and has no logarithm for $y_2 = 13$. It simulates branch 2 with $e_2 = 6$ and $z_2 = 4$:

$$
a_2 = 4^{4} \cdot 13^{-6} \equiv 3 \cdot 4 = 12 \pmod{23},
$$

and commits in branch 1 with $k = 3$, so $a_1 = 4^3 \equiv 18$. The verifier sends $e = 5$. In binary $101 \oplus 110 = 011$, so $e_1 = 3$ and $z_1 = 3 + 3 \cdot 7 = 24 \equiv 2 \pmod{11}$. The program checks this run, then lists every transcript a prover who knows $x_1$ can produce for $e = 5$, and every transcript of a prover who knows $x_2 = 9$ instead.

```python title="or_proof.py"
# An OR proof (Cramer, Damgard, Schoenmakers) in the order-11 subgroup mod 23.
# For learning only; real systems use a vetted library and a 256-bit group.
p, q, g = 23, 11, 4
Y = (8, 13)                       # 8 = 4^7 and 13 = 4^9; the prover knows one exponent


def prove(i, x, k, es, zs, e):    # knows x for branch i, simulates branch j
    j = 1 - i
    a, ee, z = [0, 0], [0, 0], [0, 0]
    ee[j], z[j] = es, zs                          # simulated: pick e_j and z_j ...
    a[j] = pow(g, zs, p) * pow(Y[j], -es, p) % p  # ... and solve for a_j
    a[i] = pow(g, k, p)                           # honest: commit with a nonce
    ee[i] = e ^ es                                # the rest of the 3-bit challenge
    z[i] = (k + ee[i] * x) % q
    return tuple(a), tuple(ee), tuple(z)


def verify(a, ee, z, e):
    return ee[0] ^ ee[1] == e and all(
        pow(g, z[b], p) == a[b] * pow(Y[b], ee[b], p) % p for b in (0, 1))


a, ee, z = prove(0, 7, 3, 6, 4, 5)            # knows x1 = 7; challenge e = 5
print("a =", a, " e1, e2 =", ee, " z =", z, " accepted:", verify(a, ee, z, 5))
runs = [(k, es, zs) for k in range(q) for es in range(8) for zs in range(q)]
S1 = {prove(0, 7, *r, 5) for r in runs}       # every transcript of the x1-prover
S2 = {prove(1, 9, *r, 5) for r in runs}       # every transcript of the x2-prover
print(len(S1), "transcripts each; same set:", S1 == S2)
```

```text id="or-proof-out"
a = (18, 12)  e1, e2 = (3, 6)  z = (2, 4)  accepted: True
968 transcripts each; same set: True
```

The two provers produce exactly the same 968 transcripts, one for each choice of $k$, $e_2$ and $z_2$, so not even an unbounded verifier can tell which witness was used. This property is called **witness indistinguishability**.

<Quiz id="q3" />

## Ring signatures from an OR proof {#ring}

An OR over $n$ branches works the same way: the prover simulates the $n - 1$ branches it has no witness for and lets the global challenge fix the last one, now with the rule that the sub-challenges add up to $e$ modulo $q$. Apply Fiat-Shamir and the result is a [ring signature](/blind-ring-group-and-adaptor-signatures): a signature that some member of a group of public keys $y_1, \dots, y_n$ signed $m$, with no way to tell which.

1. For every $j$ except her own index $s$, the signer picks $e_j$ and $z_j$ and sets $a_j = g^{z_j} y_j^{-e_j}$.
2. She picks $k$ and sets $a_s = g^k$.
3. She computes the global challenge $e = H(m \,\|\, y_1 \,\|\, \cdots \,\|\, y_n \,\|\, a_1 \,\|\, \cdots \,\|\, a_n)$.
4. Her own branch receives the residual challenge $e_s = e - \sum_{j \ne s} e_j \bmod q$ and the answer $z_s = k + e_s x_s$.

The signature is $(e_1, \dots, e_n, z_1, \dots, z_n)$. The verifier recomputes every $a_j = g^{z_j} y_j^{-e_j}$ and checks that $\sum_j e_j \equiv H(m \,\|\, y_1 \cdots \,\|\, a_n) \pmod q$. The hash must cover the message, every key and every first message: if a key were left out, the ring could be changed after signing, and if a first message were left out, the challenge would no longer come after the commitments it is meant to test.

```python id="ring-core"
def sign(msg, keys, s, x, rng, base=G):          # signer s knows x with base^x = keys[s]
    n = len(keys)
    e = [rng.randrange(Q) for _ in range(n)]     # sub-challenges of the simulated branches
    z = [rng.randrange(Q) for _ in range(n)]
    a = [pow(base, z[j], P) * pow(keys[j], -e[j], P) % P for j in range(n)]
    k = rng.randrange(Q)
    a[s] = pow(base, k, P)                       # the one honest commitment
    e[s] = (H(msg, keys, a) - sum(e) + e[s]) % Q # residual challenge for branch s
    z[s] = (k + e[s] * x) % Q
    return e, z


def verify(msg, keys, sig, base=G):
    e, z = sig
    a = [pow(base, zj, P) * pow(y, -ej, P) % P for y, ej, zj in zip(keys, e, z)]
    return sum(e) % Q == H(msg, keys, a)
```

<details><summary>Full program, with a run on a ring of three keys</summary>

```python title="ring.py"
# A ring signature: an n-way OR of Schnorr proofs made non-interactive by SHA-256.
# Toy group (squares mod 1019, order 509) for learning; use a vetted library for real.
import hashlib
import random

P, Q, G = 1019, 509, 4


def H(*parts):                                   # Fiat-Shamir challenge in Z_Q
    return int.from_bytes(hashlib.sha256(repr(parts).encode()).digest(), "big") % Q


def sign(msg, keys, s, x, rng, base=G):          # signer s knows x with base^x = keys[s]
    n = len(keys)
    e = [rng.randrange(Q) for _ in range(n)]     # sub-challenges of the simulated branches
    z = [rng.randrange(Q) for _ in range(n)]
    a = [pow(base, z[j], P) * pow(keys[j], -e[j], P) % P for j in range(n)]
    k = rng.randrange(Q)
    a[s] = pow(base, k, P)                       # the one honest commitment
    e[s] = (H(msg, keys, a) - sum(e) + e[s]) % Q # residual challenge for branch s
    z[s] = (k + e[s] * x) % Q
    return e, z


def verify(msg, keys, sig, base=G):
    e, z = sig
    a = [pow(base, zj, P) * pow(y, -ej, P) % P for y, ej, zj in zip(keys, e, z)]
    return sum(e) % Q == H(msg, keys, a)


if __name__ == "__main__":
    rng = random.Random(61)
    xs = [rng.randrange(1, Q) for _ in range(3)]
    keys = [pow(G, x, P) for x in xs]
    sig = sign("pay 5 to Bob", keys, 1, xs[1], rng)   # member 1 signs
    print("ring", keys, "signature", sig)
    print("valid:", verify("pay 5 to Bob", keys, sig))
    print("message changed:", verify("pay 9 to Bob", keys, sig))
    print("another ring:", verify("pay 5 to Bob", keys[:2] + [pow(G, 5, P)], sig))
```

```text id="ring-out"
ring [509, 953, 337] signature ([110, 247, 464], [164, 215, 164])
valid: True
message changed: False
another ring: False
```

</details>

The toy group is the subgroup of order 509 of the squares modulo 1019, and the `base` parameter will be reused for range proofs below. Monero's ring signatures, MLSAG and its successor CLSAG, are linkable variants of this construction: each signature also carries a key image derived from the signer's secret key, so the same key cannot sign twice without being noticed, which is how the currency stops double spending while hiding which output was spent.

## Equal discrete logarithms: Chaum-Pedersen {#chaum-pedersen}

Sometimes the statement is a relation between two values: $u = g^x$ and $v = h^x$ for the same unknown $x$, with two generators $g$ and $h$. Chaum and Pedersen gave the protocol in 1992. It is Schnorr's protocol run in both bases with one nonce and one challenge.

> [!DEFINITION] Chaum-Pedersen protocol
> The prover picks $k$ and sends $a_1 = g^k$ and $a_2 = h^k$. The verifier sends $e$. The prover answers $z = k + e x \bmod q$. The verifier accepts if
> $$
> g^z = a_1 u^e \quad\text{and}\quad h^z = a_2 v^e .
> $$

The difference from an AND proof is the single response. An AND of two Schnorr proofs has two responses $z_1$ and $z_2$, and so proves knowledge of two logarithms that may differ. Here one $z$ must satisfy both equations, and the extractor's $x = (z - z')(e - e')^{-1}$ is a logarithm of $u$ to the base $g$ and of $v$ to the base $h$ at the same time.

In the group of order 11 modulo 23, take $g = 4$, $h = 9$ and $x = 7$. Then $u = 4^7 \equiv 8$ and $v = 9^7 \equiv 4$. With $k = 3$ the prover sends $a_1 = 4^3 \equiv 18$ and $a_2 = 9^3 \equiv 16$. For $e = 5$ it answers $z = 3 + 5 \cdot 7 = 38 \equiv 5 \pmod{11}$, and the verifier checks

$$
\begin{aligned}
4^5 &\equiv 12, & 18 \cdot 8^5 &\equiv 18 \cdot 16 \equiv 12,\\
9^5 &\equiv 8, & 16 \cdot 4^5 &\equiv 16 \cdot 12 \equiv 8 .
\end{aligned}
$$

Equal logarithms turn up whenever someone must show that a computation used the right secret. With $u = g^x$ a public key or key share and $v = c^x$ for an ElGamal ciphertext component $c$, the proof shows that a decryption share was computed with the correct key, which is the step that keeps threshold ElGamal decryption and verifiable secret sharing honest. The elliptic-curve verifiable random function of RFC 9381 proves in the same way that its output point was computed with the secret key behind the public key.

<Quiz id="q4" />

## Guillou-Quisquater: a sigma protocol in an RSA group {#gq}

Nothing in the sigma-protocol definition requires a group of known prime order. Guillou and Quisquater built the RSA analogue of Schnorr's protocol in 1988, aimed, as their paper's title says, at security microprocessors with little memory.

> [!DEFINITION] Guillou-Quisquater identification
> Public: an [RSA](/rsa) modulus $N$, whose factors nobody needs to know, and a prime exponent $e$. The prover's secret is $s$; its public identity is $J = s^{-e} \bmod N$.
> 1. The prover picks a random $r$ and sends $a = r^e \bmod N$.
> 2. The verifier sends $c \in \{0, \dots, e - 1\}$.
> 3. The prover answers $z = r s^c \bmod N$.
>
> The verifier accepts if $z^e \equiv a J^{-c} \pmod N$.

Completeness is one line: $z^e = r^e s^{ce} = a (s^e)^c = a J^{-c}$, since $s^e = J^{-1}$. The challenge set has $e$ elements, so the knowledge error is $1/e$.

**Special soundness.** Two accepting answers $z$ and $z'$ to the same $a$, for challenges $c \ne c'$, give $(z / z')^e \equiv J^{c' - c}$. Because $e$ is prime and $0 < |c' - c| < e$, the two numbers are coprime, and Bézout's identity supplies integers $\alpha, \beta$ with $\alpha e + \beta (c' - c) = 1$. Writing $w = z / z'$,

$$
J = J^{\alpha e} \bigl(J^{c' - c}\bigr)^{\beta} = \bigl(J^{\alpha} w^{\beta}\bigr)^{e},
$$

so $J^{\alpha} w^{\beta}$ is an $e$-th root of $J$, and its inverse is an $e$-th root of $J^{-1}$, which is the secret $s$. The gcd condition is essential. If $e$ and $c' - c$ had a common factor $d > 1$, the best Bézout could give is $\alpha e + \beta (c' - c) = d$, and the extractor would find only an $e$-th root of $J^d$, which need not lead to $s$.

The program uses $N = 61 \cdot 53 = 3233$, $e = 17$ and the secret $s = 42$. A second challenge $c' = 12$ on the same $a$ gives $c' - c = 7$, and $(-2) \cdot 17 + 5 \cdot 7 = 1$.

```python title="gq.py"
# Guillou-Quisquater identification: Schnorr's idea in an RSA group.
# Toy modulus for learning; real systems use a vetted library and 2048-bit N.
N, e = 61 * 53, 17                   # public modulus and prime exponent
s = 42                               # the prover's secret
J = pow(s, -e, N)                    # the public identity: J = s^(-e) mod N
print("J =", J)

r = 99                               # commitment a = r^e
a = pow(r, e, N)
c = 5                                # challenge in {0, ..., e - 1}
z = r * pow(s, c, N) % N
print("a =", a, " c =", c, " z =", z, " accepted:", pow(z, e, N) == a * pow(J, -c, N) % N)

c2 = 12                              # the same a answered for a second challenge
z2 = r * pow(s, c2, N) % N
w = z * pow(z2, -1, N) % N           # w^e = J^(c2 - c)
d = c2 - c
alpha = next(t for t in range(-d, d + 1) if (1 - t * e) % d == 0)
beta = (1 - alpha * e) // d          # alpha * e + beta * d = 1
s_found = pow(pow(J, alpha, N) * pow(w, beta, N) % N, -1, N)
print("alpha, beta =", (alpha, beta), " extracted s =", s_found)
```

```text id="gq-out"
J = 3123
a = 281  c = 5  z = 1531  accepted: True
alpha, beta = (-2, 5)  extracted s = 42
```

Extracting $s$ is as hard as computing $e$-th roots modulo $N$, which is the [RSA problem](/rsa#assumption), so soundness rests on the RSA assumption. The simulator works as Schnorr's does: pick $c$ and $z$, then set $a = z^e J^{c}$.

<Quiz id="q5" />

## Why hidden amounts need range proofs {#why-range}

A confidential transaction hides each amount $v$ in a Pedersen commitment $g^v h^r$, and the verifier checks that the inputs and outputs balance by multiplying commitments, as the [previous chapter](/commitments-and-zero-knowledge-proofs#homomorphism) showed. The amounts live in $\mathbb{Z}_q$, however, with $q$ about $2^{256}$, and there $-1$ is the same number as $q - 1$. A "negative" amount is just a very large residue, and the balance check cannot see the difference.

In a toy group of order $q = 11$, far too small for any range proof but enough to show the wrap-around, an input of 3 can be spent as outputs of 9 and 5, because $9 + 5 = 14 \equiv 3 \pmod{11}$. The output of 5 is really $3 - 9 = -6$, and 6 units have appeared from nothing. In a real group the cheater spends an input $v_{\text{in}}$ as an output $v_{\text{in}} + w$ to a friend and an output $q - w$ as change, for any $w$ it likes.

The fix is a **range proof**, which shows in zero knowledge that the committed value lies in a small interval, here $[0, 2^n)$ with $n$ far below the bit length of $q$, so that no sum of a few outputs can wrap around. In the language of the first section, it is a proof for the relation

$$
\exists\, (v, r):\ C = g^v h^r \ \text{ and } \ 0 \le v < 2^n .
$$

It must be sound, zero knowledge and, since every output of every transaction carries one, short. Range proofs are the largest part of a confidential transaction, and the same tool appears in electronic voting, where a ballot must encode 0 or 1, and in sealed-bid auctions, where a bid must lie below a budget.

## A range proof from bits {#bit-range}

The direct construction writes $v$ in binary,

$$
v = \sum_{i=0}^{n-1} b_i\, 2^i, \qquad b_i \in \{0, 1\},
$$

commits to every bit separately with $C_i = g^{b_i} h^{r_i}$, and proves two things: that each $C_i$ hides 0 or 1, and that the bits recombine to the value inside $C$.

The first part is an OR proof. If $b_i = 0$ then $C_i = h^{r_i}$, and if $b_i = 1$ then $C_i g^{-1} = h^{r_i}$, so "the bit is 0 or 1" is the statement "I know the logarithm to the base $h$ of $C_i$ or of $C_i g^{-1}$". That is a two-member ring signature with base $h$ and keys $C_i$ and $C_i g^{-1}$.

The second part uses the homomorphism. Raising $C_i$ to $2^i$ and multiplying gives

$$
\prod_{i=0}^{n-1} C_i^{2^i} = g^{\sum_i b_i 2^i}\, h^{\sum_i r_i 2^i} = g^{v}\, h^{\sum_i 2^i r_i}.
$$

The prover publishes $\rho = \sum_i 2^i r_i - r \bmod q$, and the verifier checks $\prod_i C_i^{2^i} = C \cdot h^{\rho}$. Both sides equal $g^v h^{r + \rho}$, and $\rho$ reveals nothing, because $r$ is uniform and unknown to the verifier.

![The value v equals 11 at the top, split into four columns for bits 0 to 3 with weights 1, 2, 4 and 8 and bits 1, 1, 0, 1. Each column shows a bit commitment C i equals g to the b i times h to the r i, and below it a box saying OR proof, bit 0 or 1. Arrows from the four columns meet at the bottom check: C0 times C1 squared times C2 to the 4 times C3 to the 8 equals C times h to the rho.](figures/bit-range.svg)

*Figure 3. A range proof from bits for $n = 4$ and $v = 11$. Each bit gets its own commitment and OR proof, and one equation ties the bits to $C$.*

The program proves $0 \le 11 < 16$ in the group of order 509, using the `sign` and `verify` functions of the ring-signature program as the per-bit OR proof.

```python title="bit_range.py"
# A range proof from bits: commit to each bit of v and prove "0 or 1" with a
# two-member ring signature, then check that the bits recombine to C.
# Toy group for learning; real systems use a vetted library.
import hashlib
import math
import random
from ring import P, Q, G, sign, verify

h = pow(int.from_bytes(hashlib.sha256(b"pedersen h").digest(), "big") % P, 2, P)
rng = random.Random(4)
v, r, n = 11, rng.randrange(Q), 4
C = pow(G, v, P) * pow(h, r, P) % P               # the commitment being proved

bits = [(v >> i) & 1 for i in range(n)]           # 11 = 1 + 2 + 8
rs = [rng.randrange(Q) for _ in range(n)]
Cs = [pow(G, b, P) * pow(h, ri, P) % P for b, ri in zip(bits, rs)]
proofs = []
for b, ri, Ci in zip(bits, rs, Cs):               # C_i = h^ri (bit 0) or g h^ri (bit 1)
    keys = [Ci, Ci * pow(G, -1, P) % P]
    proofs.append(sign(("bit", C, Ci), keys, b, ri, rng, base=h))
rho = (sum(ri << i for i, ri in enumerate(rs)) - r) % Q     # published

ok_bits = all(verify(("bit", C, Ci), [Ci, Ci * pow(G, -1, P) % P], pf, base=h)
              for Ci, pf in zip(Cs, proofs))
lhs = math.prod(pow(Ci, 2 ** i, P) for i, Ci in enumerate(Cs)) % P
print("bits", bits, "bit commitments", Cs, "rho", rho)
print("every bit is 0 or 1:", ok_bits, " C0 C1^2 C2^4 C3^8 = C h^rho:", lhs == C * pow(h, rho, P) % P)
print("proof size:", n, "commitments +", 4 * n, "scalars")
```

```text id="bit-range-out"
bits [1, 1, 0, 1] bit commitments [366, 681, 596, 245] rho 177
every bit is 0 or 1: True  C0 C1^2 C2^4 C3^8 = C h^rho: True
proof size: 4 commitments + 16 scalars
```

This proof is long. Each bit needs its commitment and an OR proof, about four values of group or scalar size, so the proof grows as $\Theta(n)$. Amounts are usually 64-bit numbers, and before 2018 Monero's range proof, an optimised version of exactly this construction, took about 6 KB for every output.

> [!DEEPER] Going deeper: Monero's Borromean range proof
> In the ring-signature program one of the sub-challenges is fixed by the hash and the others, so it need not be sent, and a bit proof then needs one sub-challenge and two responses. Monero's version, a Borromean ring signature, chained the bit proofs so that a single challenge served all of them. Each of the 64 bits then cost its commitment and two responses, three 32-byte values, plus one shared challenge for the whole proof: $64 \cdot 3 \cdot 32 + 32 = 6176$ bytes.

## Bulletproofs {#bulletproofs}

Bünz, Bootle, Boneh, Poelstra, Wuille and Maxwell published Bulletproofs at IEEE Security and Privacy in 2018, building on an inner-product argument by Bootle, Cerulli, Chaidos, Groth and Petit from 2016. A Bulletproofs range proof is logarithmic in $n$ and needs no trusted setup: its public parameters are group elements obtained by hashing, so nobody holds a trapdoor for them.

> [!THEOREM] Bulletproofs range proof
> A proof that a Pedersen commitment hides a value in $[0, 2^n)$ consists of $2\lceil \log_2 n \rceil + 4$ group elements and 5 elements of $\mathbb{Z}_q$. The prover performs $O(n)$ group exponentiations. The verifier also needs $O(n)$, which a multi-exponentiation algorithm evaluates at the cost of about $O(n / \log n)$ single exponentiations. There is no trusted setup, and security rests on the discrete-logarithm assumption in the random-oracle model.

With 32-byte elements, as in the Ristretto group built on Curve25519, the sizes are easy to compute. For $n = 64$, $\lceil \log_2 64 \rceil = 6$, so the proof has $2 \cdot 6 + 4 = 16$ group elements and 5 scalars, 21 elements in all, and

$$
21 \times 32 = 672 \text{ bytes}.
$$

| $n$ | Group elements | Scalars | Bytes |
|---|---|---|---|
| 8 | 10 | 5 | 480 |
| 16 | 12 | 5 | 544 |
| 32 | 14 | 5 | 608 |
| 64 | 16 | 5 | 672 |

Doubling $n$ adds two group elements, 64 bytes. The bit-by-bit proof grows by about four values per bit, which is why the 64-bit case shrinks from over 6000 bytes to 672. In a group with larger elements the byte counts grow in proportion, though the element counts stay the same.

The construction has two layers. The first rewrites "$v$ is in range" as a single inner-product equation between two secret vectors of length $n$. The second, the inner-product argument, proves such an equation with only $2 \log_2 n$ group elements.

<Quiz id="q6" />

## From a range to an inner product {#reduction}

Let $\mathbf{a}_L = (b_0, \dots, b_{n-1})$ be the vector of bits of $v$ and $\mathbf{a}_R = \mathbf{a}_L - \mathbf{1}$, where $\mathbf{1}$ is the vector of ones. Write $\mathbf{2}^n = (1, 2, 4, \dots, 2^{n-1})$ and $\circ$ for the entry-by-entry product. Then $v$ lies in $[0, 2^n)$ exactly when there are vectors with

$$
\begin{aligned}
\langle \mathbf{a}_L, \mathbf{2}^n \rangle &= v,\\
\mathbf{a}_L \circ \mathbf{a}_R &= \mathbf{0},\\
\mathbf{a}_L - \mathbf{1} - \mathbf{a}_R &= \mathbf{0}.
\end{aligned}
$$

The second and third lines force every entry of $\mathbf{a}_L$ to satisfy $b(b - 1) = 0$, so each entry is a bit, and the first line says the bits spell $v$. For $v = 11$ and $n = 4$, $\mathbf{a}_L = (1, 1, 0, 1)$, $\mathbf{a}_R = (0, 0, -1, 0)$ and $\langle \mathbf{a}_L, \mathbf{2}^4 \rangle = 1 + 2 + 8 = 11$.

The second and third lines are $2n$ separate equations. The verifier compresses them with random challenges. With a random $y$, the $n$ equations $d_i = 0$ become one equation $\sum_i d_i y^i = 0$: if some $d_i$ were not zero, the left side would be a nonzero polynomial in $y$ of degree below $n$, which vanishes at fewer than $n$ of the $q$ possible values of $y$. A second random $z$ adds the three lines together with weights $z^2$, $z$ and 1, and after rearranging, the whole statement becomes one inner product

$$
\begin{aligned}
\bigl\langle\, & \mathbf{a}_L - z\mathbf{1},\\
& \mathbf{y}^n \circ (\mathbf{a}_R + z\mathbf{1}) + z^2 \mathbf{2}^n \,\bigr\rangle\\
&\quad = z^2 v + \delta(y, z),
\end{aligned}
$$

where $\mathbf{y}^n = (1, y, \dots, y^{n-1})$ and $\delta(y, z)$ is a number the verifier computes from the challenges alone.

The two vectors in this equation contain the bits, so the prover cannot show them. It commits to $\mathbf{a}_L$ and $\mathbf{a}_R$ in one [vector Pedersen commitment](/commitments-and-zero-knowledge-proofs#homomorphism) $A$, adds random blinding vectors committed in a second element $S$, and commits to two coefficients of the blinded inner product in $T_1$ and $T_2$. These are the 4 group elements of the formula. After a last challenge, it sends 3 scalars: the inner product $\hat t$ at the challenge point and two blinding values that let the verifier tie $\hat t$ to $C$, $T_1$, $T_2$, $A$ and $S$. What remains is to convince the verifier that two committed vectors of length $n$ really have inner product $\hat t$, and sending them would cost $2n$ scalars.

> [!DEEPER] Going deeper: the value of delta
> Expanding the left side with the three equations gives
> $$
> \begin{aligned}
> \delta(y, z) = {} & (z - z^2)\,\langle \mathbf{1}, \mathbf{y}^n \rangle\\
> & - z^3 \langle \mathbf{1}, \mathbf{2}^n \rangle .
> \end{aligned}
> $$
> Take $v = 11$, $n = 4$ and, to keep the numbers small, $y = 3$ and $z = 2$ over the integers. Then $\mathbf{y}^4 = (1, 3, 9, 27)$, the left vector is $(-1, -1, -2, -1)$ and the right vector is $(2, 6, 9, 54) + (4, 8, 16, 32) = (6, 14, 25, 86)$. Their inner product is $-6 - 14 - 50 - 86 = -156$. On the right, $\langle \mathbf{1}, \mathbf{y}^4 \rangle = 40$ and $\langle \mathbf{1}, \mathbf{2}^4 \rangle = 15$, so $4 \cdot 11 + (2 - 4) \cdot 40 - 8 \cdot 15 = -156$ as well.

## The inner-product argument {#ipa}

The inner-product argument proves knowledge of vectors $\mathbf{a}, \mathbf{b}$ of length $n = 2^k$ with $P = \mathbf{g}^{\mathbf{a}} \mathbf{h}^{\mathbf{b}} u^{c}$ and $c = \langle \mathbf{a}, \mathbf{b} \rangle$, where $\mathbf{g}^{\mathbf{a}}$ means $\prod_i g_i^{a_i}$. Its idea is to halve the problem in every round. Split each vector into halves, $\mathbf{a}_L, \mathbf{a}_R$ and $\mathbf{b}_L, \mathbf{b}_R$, and after a challenge $x$ fold them into

$$
\begin{aligned}
\mathbf{a}' &= x\, \mathbf{a}_L + x^{-1} \mathbf{a}_R,\\
\mathbf{b}' &= x^{-1} \mathbf{b}_L + x\, \mathbf{b}_R .
\end{aligned}
$$

The new inner product is the old one plus two cross terms:

$$
\begin{aligned}
\langle \mathbf{a}', \mathbf{b}' \rangle
&= \langle \mathbf{a}_L, \mathbf{b}_L \rangle + \langle \mathbf{a}_R, \mathbf{b}_R \rangle\\
&\quad + x^2 \langle \mathbf{a}_L, \mathbf{b}_R \rangle + x^{-2} \langle \mathbf{a}_R, \mathbf{b}_L \rangle\\
&= c + x^2 c_L + x^{-2} c_R .
\end{aligned}
$$

The $x \cdot x^{-1}$ factors cancel in the first two products, which together are $c$. Before seeing $x$, the prover sends two group elements $L$ and $R$ that commit to the cross terms $c_L = \langle \mathbf{a}_L, \mathbf{b}_R \rangle$ and $c_R = \langle \mathbf{a}_R, \mathbf{b}_L \rangle$, together with the matching halves of the generators. The verifier folds the generators the opposite way, $\mathbf{g}' = \mathbf{g}_L^{x^{-1}} \circ \mathbf{g}_R^{x}$ and $\mathbf{h}' = \mathbf{h}_L^{x} \circ \mathbf{h}_R^{x^{-1}}$, and updates $P' = L^{x^2} P R^{x^{-2}}$. Then $P' = \mathbf{g}'^{\mathbf{a}'} \mathbf{h}'^{\mathbf{b}'} u^{\langle \mathbf{a}', \mathbf{b}' \rangle}$ is the same kind of statement at half the length.

A small example modulo 13: $\mathbf{a} = (1, 2)$ and $\mathbf{b} = (3, 4)$ have $c = 3 + 8 = 11$, $c_L = 1 \cdot 4 = 4$ and $c_R = 2 \cdot 3 = 6$. With $x = 2$ and $x^{-1} = 7$ (since $2 \cdot 7 = 14 \equiv 1$), the folded vectors are $a' = 2 + 14 \equiv 3$ and $b' = 21 + 8 \equiv 3$, so $\langle \mathbf{a}', \mathbf{b}' \rangle = 9$. The formula agrees: $x^{-2} = 49 \equiv 10$ and $11 + 4 \cdot 4 + 10 \cdot 6 = 87 \equiv 9 \pmod{13}$.

![A staircase of vectors. At the top a row of 8 cells labelled a, then a row of 4 cells, then 2 cells, then 1 cell. Between consecutive rows an arrow is labelled with the round number, the two group elements L and R the prover sends, and the challenge x. At the bottom: n equals 8 takes 3 rounds, so the proof is 6 group elements and 2 scalars instead of 16 scalars.](figures/halving.svg)

*Figure 4. Each round of the inner-product argument halves the vectors and costs two group elements.*

After $\log_2 n$ rounds each vector has one entry, and the prover sends these two scalars $a$ and $b$. The verifier checks $P^{(k)} = g^{a} h^{b} u^{ab}$ with the fully folded generators, which it can compute as one large multi-exponentiation at the end. The proof is $2 \log_2 n$ group elements and 2 scalars. Added to the 4 group elements and 3 scalars of the first layer, this is the $2\lceil \log_2 n \rceil + 4$ group elements and 5 scalars of the theorem.

The program folds two random vectors of length 8 modulo the prime $2^{61} - 1$ and checks the cross-term identity in every round.

```python title="fold.py"
# Folding two vectors in half while tracking their inner product, as the
# inner-product argument does. Arithmetic modulo the prime 2^61 - 1.
import random

p = 2 ** 61 - 1
ip = lambda u, v: sum(s * t for s, t in zip(u, v)) % p
rng = random.Random(8)
a = [rng.randrange(p) for _ in range(8)]
b = [rng.randrange(p) for _ in range(8)]
c = ip(a, b)
while len(a) > 1:
    m = len(a) // 2
    L, R = ip(a[:m], b[m:]), ip(a[m:], b[:m])      # the two cross terms
    x = rng.randrange(1, p)                         # the verifier's challenge
    xi = pow(x, -1, p)
    a = [(x * s + xi * t) % p for s, t in zip(a[:m], a[m:])]
    b = [(xi * s + x * t) % p for s, t in zip(b[:m], b[m:])]
    c = (c + x * x * L + xi * xi * R) % p           # the claimed new product
    print("length", len(a), " <a', b'> = c + x^2 L + x^-2 R:", ip(a, b) == c)
print("one scalar each is left: a * b =", a[0] * b[0] % p == c)
```

It prints `True` for the identity in each of the 3 rounds, after which a single product of two scalars equals the tracked value $c$.

The full argument, with generators, commitments and Fiat-Shamir challenges in the toy group of order 509, fits in one page. In its run the proof for two vectors of length 8 is 3 pairs $(L, R)$ and 2 scalars, the verifier accepts it, and changing one $L$ makes it reject.

<details><summary>Full program: the inner-product argument in a toy group</summary>

```python title="ipa.py"
# The inner-product argument of Bulletproofs (without zero knowledge), in a toy group.
# It shows P = g^a h^b u^<a,b> for vectors a, b of length 8 with 3 L's, 3 R's and
# 2 scalars. For learning only; real systems use a vetted library and a 256-bit group.
import hashlib
import random

P_, Q = 1019, 509                     # squares mod the safe prime 1019 have order 509


def gen(label):                       # a generator nobody knows a logarithm of
    d = hashlib.sha256(label.encode()).digest()
    return pow(int.from_bytes(d, "big") % P_, 2, P_)


def H(*parts):                        # Fiat-Shamir challenge, never 0
    d = hashlib.sha256(repr(parts).encode()).digest()
    return 1 + int.from_bytes(d, "big") % (Q - 1)


def mexp(bases, exps):                # product of bases[i]^exps[i]
    out = 1
    for B, x in zip(bases, exps):
        out = out * pow(B, x % Q, P_) % P_
    return out


ip = lambda u, v: sum(s * t for s, t in zip(u, v)) % Q
n = 8
g = [gen(f"g{i}") for i in range(n)]
h = [gen(f"h{i}") for i in range(n)]
u = gen("u")


def fold_gens(g, h, x):
    m, xi = len(g) // 2, pow(x, -1, Q)
    g2 = [pow(s, xi, P_) * pow(t, x, P_) % P_ for s, t in zip(g[:m], g[m:])]
    h2 = [pow(s, x, P_) * pow(t, xi, P_) % P_ for s, t in zip(h[:m], h[m:])]
    return g2, h2


def prove(g, h, P, a, b):
    proof = []
    while len(a) > 1:
        m = len(a) // 2
        L = mexp(g[m:] + h[:m] + [u], a[:m] + b[m:] + [ip(a[:m], b[m:])])
        R = mexp(g[:m] + h[m:] + [u], a[m:] + b[:m] + [ip(a[m:], b[:m])])
        x = H(P, L, R)
        xi = pow(x, -1, Q)
        proof.append((L, R))
        a = [(x * s + xi * t) % Q for s, t in zip(a[:m], a[m:])]
        b = [(xi * s + x * t) % Q for s, t in zip(b[:m], b[m:])]
        g, h = fold_gens(g, h, x)
        P = pow(L, x * x, P_) * P * pow(R, xi * xi % Q, P_) % P_
    return proof, a[0], b[0]


def verify(g, h, P, proof, a, b):
    for L, R in proof:                # the verifier folds the generators itself
        x = H(P, L, R)
        xi = pow(x, -1, Q)
        g, h = fold_gens(g, h, x)
        P = pow(L, x * x, P_) * P * pow(R, xi * xi % Q, P_) % P_
    return P == pow(g[0], a, P_) * pow(h[0], b, P_) * pow(u, a * b, P_) % P_


rng = random.Random(16)
a = [rng.randrange(Q) for _ in range(n)]
b = [rng.randrange(Q) for _ in range(n)]
P = mexp(g + h + [u], a + b + [ip(a, b)])
proof, fa, fb = prove(g, h, P, a, b)
print("rounds:", len(proof), " proof: L, R pairs", proof, "and scalars", (fa, fb))
print("accepted:", verify(g, h, P, proof, fa, fb))
bad = [(proof[0][0] * u % P_, proof[0][1])] + proof[1:]
print("one L changed:", verify(g, h, P, bad, fa, fb))
print("sent:", 2 * len(proof), "group elements + 2 scalars instead of", 2 * n, "scalars")
```

```text id="ipa-out"
rounds: 3  proof: L, R pairs [(761, 397), (297, 835), (883, 825)] and scalars (41, 429)
accepted: True
one L changed: False
sent: 6 group elements + 2 scalars instead of 16 scalars
```

</details>

Soundness comes from the same rewinding idea as before. An extractor that obtains answers for several challenges $x$ in one round can solve for the unfolded vectors, round by round, unless the prover knows a relation among the generators, which would break the discrete-logarithm assumption. This version reveals the final scalars and so is not zero knowledge by itself; in a range proof the vectors it is applied to are already blinded.

## Aggregation and deployment {#deployment}

A transaction usually has several outputs, and Bulletproofs can prove all their ranges at once. For $m$ values of $n$ bits each, the prover concatenates the bit vectors into one vector of length $mn$ and runs a single inner-product argument on it. The proof then has 5 scalars and

$$
2\lceil \log_2 (mn) \rceil + 4 \ \text{group elements.}
$$

Four 64-bit outputs proved separately take $4 \times 672 = 2688$ bytes. Aggregated, $\log_2 256 = 8$, so the proof has $2 \cdot 8 + 4 = 20$ group elements and 5 scalars, $25 \times 32 = 800$ bytes. Each doubling of the number of outputs adds only 64 bytes.

Monero switched to Bulletproofs with version 0.13, "Beryllium Bullet", at its network upgrade of October 2018. The typical transaction shrank by about 80 percent, and fees, which are charged by size, fell by an even larger fraction. In August 2022 Monero moved on to Bulletproofs+, a variant with slightly smaller proofs. The Mimblewimble currencies Grin and Beam also use Bulletproofs for their range proofs, and the inner-product argument is used more widely wherever a proof system must avoid a trusted setup.

The verifier's work is the limitation. Folding the generators costs it $O(n)$ exponentiations, so checking a proof takes time linear in the size of the statement, unlike the proof itself. For a few 64-bit outputs this is cheap. For a statement with millions of constraints, such as the execution of a whole program, a linear verifier is too slow, and Bulletproofs are not a succinct proof system: short proofs and fast verification are separate properties. The [next chapter](/snarks-plonk-and-starks) turns to SNARKs and STARKs, which keep both the proof and its verification small for statements of any size, at the price of a trusted setup or of larger proofs.

<Quiz id="q7" />

<Quiz id="q8" />

## Sources {#sources}

- Damgård, "On Σ-protocols", lecture notes, Aarhus University.
- Cramer, Damgård and Schoenmakers, "Proofs of Partial Knowledge and Simplified Design of Witness Hiding Protocols", CRYPTO 1994.
- Chaum and Pedersen, "Wallet Databases with Observers", CRYPTO 1992.
- Guillou and Quisquater, "A Practical Zero-Knowledge Protocol Fitted to Security Microprocessor Minimizing Both Transmission and Memory", EUROCRYPT 1988.
- Goldberg, Reyzin, Papadopoulos and Včelák, RFC 9381, "Verifiable Random Functions (VRFs)", 2023.
- Bootle, Cerulli, Chaidos, Groth and Petit, "Efficient Zero-Knowledge Arguments for Arithmetic Circuits in the Discrete Log Setting", EUROCRYPT 2016.
- Bünz, Bootle, Boneh, Poelstra, Wuille and Maxwell, "Bulletproofs: Short Proofs for Confidential Transactions and More", IEEE Symposium on Security and Privacy 2018.
- Monero Project, release announcement of Monero 0.13 "Beryllium Bullet", 2018, and "Monero will undergo a network upgrade on 13th August, 2022", 2022.
