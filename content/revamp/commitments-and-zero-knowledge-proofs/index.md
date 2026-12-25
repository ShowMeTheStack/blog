---
title: "Commitments and Zero-Knowledge Proofs"
slug: "commitments-and-zero-knowledge-proofs"
date: "2026-12-24"
updated: "2026-12-24"
description: "How to seal a value now and open it later with hash and Pedersen commitments, and how to prove a statement while revealing nothing else: the cave, graph isomorphism, simulators and extractors, Schnorr's protocol, Fiat-Shamir and trusted setup."
tags: [cryptography, commitments, pedersen-commitments, zero-knowledge, interactive-proofs, graph-isomorphism, schnorr, fiat-shamir, trusted-setup]
series: "cryptography"
series_order: 60
teaches: [crypto-commitment-definitions, crypto-commitment-impossibility, crypto-hash-commitment-proof, crypto-timed-commitments, crypto-trapdoor-commitments, crypto-homomorphic-commitments, crypto-confidential-amounts, crypto-vector-pedersen, crypto-coin-flipping, crypto-commit-reveal-applications, crypto-zero-knowledge-proofs, crypto-zk-cave, crypto-graph-isomorphism-zk, crypto-interactive-proof-definition, crypto-zk-simulator, crypto-zk-flavours, crypto-proofs-of-knowledge, crypto-nizk-fiat-shamir, crypto-zk-deployments, crypto-trusted-setup]
mentions: [crypto-hash-commitment, crypto-hiding-and-binding, crypto-pedersen-commitment, crypto-fiat-shamir, crypto-random-oracle-methodology, crypto-discrete-log-problem, crypto-collision-resistance, schnorr-identification, sigma-protocols, schnorr-signatures, forking-lemma, crypto-range-proofs, crypto-snarks, crypto-starks, crypto-time-lock-puzzles, bls-signatures]
prerequisites: [applications-of-hash-functions, groups-for-cryptography, schnorr-dsa-and-ecdsa, blind-ring-group-and-adaptor-signatures]
merged_from: []
---

A commitment lets you fix a value now and reveal it later, in such a way that nobody learns the value early and you cannot change it afterwards. A zero-knowledge proof lets you convince someone that a statement is true while telling them nothing else about it. The first tool is the building block of the second: almost every zero-knowledge protocol in this chapter begins by committing to something.

The chapter builds commitments from a hash and from a prime-order group, then develops zero knowledge from a story about a cave to precise definitions, Schnorr's protocol, the Fiat-Shamir transform and the setup ceremonies of deployed systems.

**Prerequisites:** [commitments and the random-oracle model](/applications-of-hash-functions#commitments), [discrete logarithms](/groups-for-cryptography#dlp) and [Schnorr's identification protocol](/schnorr-dsa-and-ecdsa#identification).

## Sealing a value and opening it later {#commitment-schemes}

Suppose companies bid for a contract on a public bulletin board. If bids are posted in the clear, whoever posts last can underbid everyone by one unit. Each bidder needs a digital sealed envelope: nobody can read the card inside, and nobody can swap it once the envelope is on the table. When bidding closes, every envelope is opened in public.

A commitment scheme has two phases. In the **commit** phase the committer publishes a short value $c$ that depends on the message. In the **open** phase, which may come much later, the committer reveals the message and the randomness used, and anyone can check that they match $c$.

> [!DEFINITION] Commitment scheme
> A commitment scheme has two algorithms. $\mathrm{Commit}(m, r) \to c$ takes a message $m$ and randomness $r$ and outputs a commitment $c$. $\mathrm{Open}(c, m, r) \to \{0, 1\}$ accepts or rejects a claimed opening. Three properties are required.
> - **Correctness:** an honest opening always verifies, $\mathrm{Open}(\mathrm{Commit}(m, r), m, r) = 1$.
> - **Hiding:** for any two messages $m_0, m_1$, the distribution of $\mathrm{Commit}(m_0, r)$ over a random $r$ is indistinguishable from that of $\mathrm{Commit}(m_1, r)$. Hiding is *perfect* if the two distributions are identical, *statistical* if their distance is negligible, and *computational* if no efficient algorithm can tell them apart.
> - **Binding:** no efficient adversary can output a commitment $c$ and two openings $(m, r)$ and $(m', r')$ with $m \ne m'$ that both verify. Binding is *perfect* if no such pair exists at all.

![Three stacked boxes joined by arrows: commit, with c = Commit(m, r) and publish c; open, later, with reveal (m, r); verify, with Open(c, m, r) = 1. Notes beside them: hiding, c reveals nothing about m; binding, no second opening to a message m′ ≠ m; correctness, an honest opening always passes.](figures/commit-lifecycle.svg)

*Figure 1. The life of a commitment. Hiding matters while the commitment is sealed, binding matters when it is opened.*

Hiding is an indistinguishability game like those of the [security-games chapter](/security-games); binding is a search problem, like finding a collision.

## Hiding and binding cannot both be perfect {#impossibility}

No commitment resists unlimited computing power on both counts, and the reason takes two sentences.

If binding is perfect, each commitment $c$ is consistent with exactly one message. An adversary with unlimited time can try every pair $(m, r)$ until it finds the one that produces $c$, so hiding holds only against bounded adversaries. If hiding is perfect (or even statistical), a commitment to $m_0$ and a commitment to $m_1$ look the same, so most commitments have openings to both messages. A committer with unlimited time can search for the second opening, so binding holds only against bounded committers.

Every scheme therefore leans on a hardness assumption for at least one of the two properties, and designers choose which.

- **Hash commitments** are computationally hiding and computationally binding.
- **Pedersen commitments** are perfectly hiding and computationally binding.
- **ElGamal-style commitments** $(g^r, g^m h^r)$ are perfectly binding, since the first component fixes $r$ and then the second fixes $m$, and computationally hiding under the decisional Diffie-Hellman assumption.

The choice follows the threat. A ballot commitment kept on a public board for decades should be perfectly hiding, because future computers will still see it, while binding only has to hold until the election closes.

## Committing with a hash {#hash-commitments}

The simplest commitment uses a hash function. To commit to $m$, pick a fresh random string $r$ of 256 bits and publish

$$
c = H(r \,\|\, m).
$$

To open, reveal $m$ and $r$; the verifier recomputes the hash. Because $r$ has a fixed length, it is clear where $r$ ends and $m$ begins.

> [!THEOREM] Security of the hash commitment
> If $H$ is collision resistant, the commitment $H(r \,\|\, m)$ is computationally binding. If $H$ is modelled as a random oracle and $r$ has 256 uniform bits, the commitment is hiding: an adversary that makes $Q$ queries to $H$ distinguishes commitments to two messages with advantage at most $Q / 2^{256}$.

> [!PROOF]
> *Binding.* Two valid openings $(m, r)$ and $(m', r')$ with $m \ne m'$ are two different inputs $r \,\|\, m \ne r' \,\|\, m'$ with the same hash, which is a collision of $H$.
>
> *Hiding.* A random oracle returns an independent uniform string for every new input. Unless the adversary has asked the oracle for exactly $r \,\|\, m_0$ or $r \,\|\, m_1$, the commitment is a uniform 256-bit string that does not depend on the message. Each query names one value of $r$, which matches the secret one with probability $2^{-256}$, so $Q$ queries succeed with probability at most $Q / 2^{256}$.

The binding proof needs **collision resistance**, which is stronger than second-preimage resistance. A cheating bidder does not have to match a commitment someone else made, because the cheater creates $c$. Any two inputs with the same hash, one ending in 500 and one ending in 600, give a commitment the cheater can open either way.

**Why $r$ is needed.** Without randomness, $c = H(m)$ is still binding, but it is not hiding when $m$ has few possible values, such as a yes-or-no vote: anyone can hash every candidate. The program commits to a bid of 500 and then shows a bare hash giving a vote away.

```python title="sealed_bid.py"
# Hash commitments c = SHA-256(r || m): a sealed bid, then a vote without r.
# For learning only; real systems use a vetted library and secrets.token_bytes(32).
import hashlib


def commit(m: bytes, r: bytes) -> bytes:
    return hashlib.sha256(r + m).digest()        # r has a fixed 32 bytes


def opens(c: bytes, m: bytes, r: bytes) -> bool:
    return commit(m, r) == c


assert hashlib.sha256(b"abc").hexdigest().startswith("ba7816bf")   # FIPS 180-2 example
r = hashlib.sha256(b"repeatable stand-in for 32 random bytes").digest()
c = commit(b"500", r)
print("c =", c.hex()[:16] + "...", f"({8 * len(c)} bits, r has {8 * len(r)})")
print("opens as 500:", opens(c, b"500", r))
print("opens as 600:", opens(c, b"600", r))

votes = [b"yes", b"no"]
bare = hashlib.sha256(b"yes").digest()            # a 'commitment' with no r
print("H(vote) gives away:", [v.decode() for v in votes if hashlib.sha256(v).digest() == bare])
salted = commit(b"yes", r)
print("H(r || vote) gives away:", [v.decode() for v in votes if hashlib.sha256(v).digest() == salted])
```

```text id="sealed-bid-out"
c = 019ba9a973361fd6... (256 bits, r has 256)
opens as 500: True
opens as 600: False
H(vote) gives away: ['yes']
H(r || vote) gives away: []
```

To reopen the commitment as 600 the bidder would need some $r'$ with $\mathrm{SHA\text{-}256}(r' \,\|\, 600) = c$, a preimage search over 256-bit outputs. The salted vote resists guessing because the guesser would have to try all $2^{256}$ values of $r$.

<Quiz id="q1" />

## Timed and trapdoor commitments {#variants}

A **timed commitment** (Boneh and Naor, 2000) can be forced open by the receiver with a large but bounded amount of work, so a committer who refuses to open cannot keep the value hidden forever. It is built from the time-lock puzzle of Rivest, Shamir and Wagner (1996). The puzzle asks for $a^{2^T} \bmod N$ for an RSA modulus $N$. Whoever knows the factors of $N$ reduces the exponent $2^T$ modulo $\varphi(N)$ and answers at once. Everyone else must perform $T$ squarings one after another, and no way is known to share that work among many processors. Setting $T$ fixes the time a forced opening takes.

A **trapdoor commitment**, also called an equivocable commitment, comes with a secret trapdoor that lets its holder open a commitment to any value. The scheme is safe as long as no real participant knows the trapdoor. Inside security proofs a simulator is handed the trapdoor so that it can commit first and decide later, which is how several zero-knowledge and signature proofs are built. The Pedersen commitment of the next section is a trapdoor commitment, and its trapdoor is a discrete logarithm.

## Pedersen commitments {#pedersen}

Torben Pedersen introduced in 1991 a commitment that hides perfectly. It works in a cyclic group $\mathbb{G}$ of prime order $q$ with two generators $g$ and $h$ such that nobody knows $\log_g h$. To commit to $m \in \mathbb{Z}_q$, pick $r$ uniformly in $\mathbb{Z}_q$ and publish

$$
C = g^m h^r .
$$

> [!THEOREM] Pedersen commitments
> The Pedersen commitment is perfectly hiding. It is computationally binding: anyone who opens one commitment in two ways can compute $\log_g h$.

> [!PROOF]
> *Hiding.* Fix $m$. Because $h$ generates $\mathbb{G}$, the map $r \mapsto g^m h^r$ is a bijection from $\mathbb{Z}_q$ onto $\mathbb{G}$. A uniform $r$ therefore makes $C$ a uniform group element, whatever $m$ is, so $C$ carries no information about $m$ at all.
>
> *Binding.* Suppose $g^m h^r = g^{m'} h^{r'}$ with $m \ne m'$. Then $g^{m - m'} = h^{r' - r}$, and $r \ne r'$ because otherwise $m = m'$. Taking logarithms to base $g$ gives
>
> $$
> \log_g h = (m - m')(r' - r)^{-1} \bmod q .
> $$

The argument also explains where $h$ must come from. If the person who chose $h$ picked $h = g^t$ for a $t$ they remember, they hold the trapdoor $t$ and can open any commitment to any value. Standards therefore derive generators by hashing a public label to a group element, so that nobody could have arranged a known relation; such values are called nothing-up-my-sleeve numbers.

The programs of this and the next section share a small helper module, `toygroup`. It uses the squares modulo the safe prime $P = 1019 = 2 \cdot 509 + 1$, which form a group of prime order $Q = 509$, and hashes labels to generators.

<details><summary>Full program: the helper module toygroup</summary>

```python title="toygroup.py"
# A toy group for learning: the squares modulo the safe prime P = 2Q + 1.
# They form a cyclic group of prime order Q. Real systems use a vetted
# library and a group with about 2^256 elements.
import hashlib

P, Q = 1019, 509


def element(label: str) -> int:
    """Hash a public label to an element of order Q (nothing up my sleeve)."""
    n = 0
    while True:
        d = hashlib.sha256(f"{label}/{n}".encode()).digest()
        x = pow(int.from_bytes(d, "big") % P, 2, P)    # a square lies in the subgroup
        if x > 1:
            return x
        n += 1


assert all(pow(a, Q, P) == 1 for a in (element("g"), element("h")))
```

</details>

The program commits to 42, counts the openings for every possible message, and then plays someone who knows the trapdoor, which in a group this small can be found by trying all exponents.

```python title="pedersen.py"
# Pedersen commitments C = g^m h^r in the toy group of order Q = 509.
from toygroup import P, Q, element

g, h = element("g"), element("h")


def commit(m, r):
    return pow(g, m % Q, P) * pow(h, r % Q, P) % P


C = commit(42, 100)
print("g =", g, " h =", h, " C = commit(42, 100) =", C)

# Perfect hiding: every message m has exactly one r that opens C.
counts = [sum(commit(m, r) == C for r in range(Q)) for m in range(Q)]
print("messages C opens to:", len(counts), " openings per message:", set(counts))

# The trapdoor t = log_g h (found here by brute force) opens C to anything.
t = next(e for e in range(Q) if pow(g, e, P) == h)
r7 = (100 + (42 - 7) * pow(t, -1, Q)) % Q
print("t =", t, " opens as 7 with r =", r7, ":", commit(7, r7) == C)

# Two openings of one C give t back, so binding is as hard as the discrete log.
print("t from the two openings:", (42 - 7) * pow(r7 - 100, -1, Q) % Q)
```

```text id="pedersen-out"
g = 222  h = 516  C = commit(42, 100) = 366
messages C opens to: 509  openings per message: {1}
t = 205  opens as 7 with r = 125 : True
t from the two openings: 205
```

The second line is perfect hiding: the commitment 366 is equally consistent with all 509 messages. The last two lines are the two halves of the binding proof: the trapdoor gives a second opening, and a second opening gives the trapdoor.

<Quiz id="q2" />

<Quiz id="q3" />

## Adding hidden amounts {#homomorphism}

Pedersen commitments can be combined without opening them. Multiplying two commitments adds both the messages and the randomness:

$$
\begin{aligned}
C_1 C_2 &= g^{m_1} h^{r_1} \cdot g^{m_2} h^{r_2}\\
&= g^{m_1 + m_2} h^{r_1 + r_2}.
\end{aligned}
$$

This additive homomorphism is what lets a payment system check that money is conserved without seeing any amounts, the idea behind confidential transactions. Suppose a coin worth 10 is committed as $C_{in} = g^{10} h^{r_{in}}$ and is spent as two outputs worth 5 each, $C_1 = g^{5} h^{r_1}$ and $C_2 = g^{5} h^{r_2}$. The sender picks $r_1$ freely and sets $r_2 = r_{in} - r_1 \bmod q$. A verifier who sees only the three group elements checks

$$
C_{in} = C_1 C_2,
\quad\text{that is}\quad
g^{10} h^{r_{in}} = g^{5 + 5} h^{r_1 + r_2},
$$

and learns that the outputs add up to the input without learning any amount.

This check alone is not enough. Exponents live modulo $q$, so a cheater can spend the coin of 10 as an output of 20 to a friend and an output of $-10$ as change. The balance check passes, and 10 units of money appear from nowhere. Every output therefore also carries a **range proof**, which shows in zero knowledge that the committed amount lies in a small interval such as $0$ to $2^{64} - 1$. Range proofs are the subject of the [next chapter](/sigma-protocols-and-bulletproofs).

A **vector Pedersen commitment** commits to a whole vector with one group element:

$$
C = h^r \, g_1^{m_1} g_2^{m_2} \cdots g_n^{m_n}.
$$

It is the commitment behind Bulletproofs, where a single group element stands for a long secret vector. Binding now needs more than one unknown logarithm: nobody may know any relation among $g_1, \dots, g_n, h$. If $g_2 = g_1^2$, for example, the vectors $(2, 0)$ and $(0, 1)$ in the first two positions give the same commitment. Implementations derive each $g_i$ by hashing its index, exactly as the toy module hashes labels.

<details><summary>Full program: balances and vector commitments, with its output</summary>

```python title="ct_balance.py"
# Confidential amounts: the product of Pedersen commitments commits to the sum.
from toygroup import P, Q, element

g, h = element("g"), element("h")


def commit(m, r):
    return pow(g, m % Q, P) * pow(h, r % Q, P) % P


r_in, r1 = 123, 77
r2 = (r_in - r1) % Q                       # the sender makes the r's add up
C_in = commit(10, r_in)                    # a coin worth 10
C1, C2 = commit(5, r1), commit(5, r2)      # two outputs worth 5 each
print("10 = 5 + 5 balances:", C_in == C1 * C2 % P)

C3, C4 = commit(20, r1), commit(-10, r2)   # a cheat: outputs 20 and -10
print("10 = 20 + (-10) balances:", C_in == C3 * C4 % P, " -10 is stored as", -10 % Q)

# Vector Pedersen: one element commits to a whole vector.
gs = [element(f"vec/{i}") for i in range(3)]


def vec(ms, r):                            # h^r * g_1^m_1 * g_2^m_2 * g_3^m_3
    C = pow(h, r, P)
    for gi, mi in zip(gs, ms):
        C = C * pow(gi, mi, P) % P
    return C


print("commitment to (3, 1, 4):", vec((3, 1, 4), 9))
gs[1] = gs[0] ** 2 % P                     # a known relation g_2 = g_1^2 ...
print("(2, 0, 0) and (0, 1, 0) collide:", vec((2, 0, 0), 9) == vec((0, 1, 0), 9))
```

```text id="ct-balance-out"
10 = 5 + 5 balances: True
10 = 20 + (-10) balances: True  -10 is stored as 499
commitment to (3, 1, 4): 396
(2, 0, 0) and (0, 1, 0) collide: True
```

</details>

In the toy group the change of $-10$ is stored as 499, and a range proof is how the verifier rejects it without opening it.

## Commitments at work {#applications}

**Flipping a coin by telephone.** Alice and Bob want a fair random bit but do not trust each other. In Manuel Blum's protocol (1981), Alice commits to a bit $a$, Bob replies with a bit $b$, Alice opens her commitment, and the result is $a \oplus b$. Binding stops Alice from changing her bit once she has seen Bob's, and hiding stops Bob from choosing his bit to match hers. One weakness remains: Alice learns the outcome first and can refuse to open if she lost. A timed commitment lets Bob force the opening.

![A sequence diagram between Alice and Bob. Alice sends c = Commit(a, r), sealing her bit a; Bob sends his bit b; Alice sends the opening (a, r); both output a XOR b. Notes: binding stops Alice from changing a, hiding stops Bob from matching a.](figures/coin-flip.svg)

*Figure 2. Blum's coin flip. Each side is protected by a different property of the commitment.*

**Sealed-bid auctions.** Each bidder posts $c_i = \mathrm{Commit}(b_i, r_i)$ before the deadline and opens it afterwards: hiding protects bids while the auction runs, and binding stops revisions. In a second-price (Vickrey) auction the winner pays the second-highest bid, which makes bidding one's true value the best strategy.

**Voting.** Committed or encrypted ballots go on a public board and are opened, or added up homomorphically, after the polls close, so nobody can change a ballot after seeing partial results.

**Shared randomness.** In a commit-reveal beacon, every participant commits to a random value, all of them reveal, and the output is the XOR of the values. The last participant to reveal can still bias the result, by seeing everyone else's value and then deciding whether to reveal at all. Ethereum's RANDAO is a variant: each block proposer reveals a BLS signature over the epoch number, which is deterministic and so committed in advance by the proposer's public key, and the reveals are XORed together. The output is hard to predict, but a proposer near the end of an epoch can bias it by withholding a block. The NIST randomness beacon signs and hash-chains its pulses, and each pulse carries a precommitment value that binds it to the next.

**Commitments inside other protocols.** Challenge-response authentication often hides one. In a Schnorr signature the nonce point $R = g^k$ commits the signer to its randomness before the challenge is computed. The next sections show that this first message is what makes zero-knowledge proofs possible.

<Quiz id="q4" />

## What a zero-knowledge proof promises {#zk-goal}

An ordinary proof also explains: after reading it you know why the statement is true and can repeat the argument. Sometimes the explanation is what must stay secret.

- A user wants to log in by showing that she knows the password behind a stored value, without sending the password.
- A voter wants to show that an encrypted ballot contains 0 or 1, without showing which.
- A payer wants to show that a hidden transaction balances and has no negative outputs, without showing the amounts.

In each case a public **statement** $x$ is made true by a secret **witness** $w$: the password, the vote and its randomness, the amounts and their blinding values. A **zero-knowledge proof** convinces a verifier that $x$ is true and conveys nothing beyond that fact. Shafi Goldwasser, Silvio Micali and Charles Rackoff introduced the idea in 1985 (the journal version appeared in 1989), together with a way to measure how much knowledge a proof transfers.

## The cave {#cave}

Jean-Jacques Quisquater and his coauthors explained the idea in 1989 with a story. A cave has one entrance that splits into two passages, left and right, which meet again deep inside at a door. The door opens only for someone who knows a secret word. Alice claims to know the word and Bob wants to be convinced without hearing it.

![A ring-shaped cave seen from above, with the entrance at the top where Bob stands, a left and a right passage, and a locked door where they meet at the bottom. Alice is in the left passage. A panel lists one round: Alice walks down one side, Bob calls left or right, Alice comes back out the side he called; a cheater passes a round with chance 1/2 and k rounds with chance 2 to the minus k.](figures/cave.svg)

*Figure 3. The cave. Only someone who can open the door can always come back out the passage Bob names.*

In one round Bob waits outside while Alice walks down a passage of her choice. Bob then steps to the fork and calls "left" or "right" at random, and Alice must come back through the passage he named. If she knows the word she always can. If she does not, she passes only when Bob happens to call the side she entered, with probability $1/2$.

The rounds are independent, so a cheater survives $k$ rounds with probability $2^{-k}$. After 20 rounds that is

$$
2^{-20} \approx 9.5 \times 10^{-7},
$$

about one chance in a million. Bob learns nothing about the word: all he sees is Alice coming out of the passage he asked for, which he could have predicted.

Now suppose Bob films all 20 rounds and shows the film to Carol. Carol should not be convinced: Alice and a friend could stage the same film by agreeing on the calls beforehand, or by keeping only the successful takes. Bob was convinced because he chose the calls himself, after Alice had committed to a passage. This **non-transferability** is a feature: a proof given to one verifier cannot be forwarded to persuade, or coerce, anybody else.

<Quiz id="q5" />

## Graph isomorphism in zero knowledge {#graph-isomorphism}

A real protocol needs a hard problem. Two graphs $G_1$ and $G_2$ on the same $n$ vertices are **isomorphic** if some relabelling $\pi$ of the vertices turns the edges of $G_1$ exactly into the edges of $G_2$, written $\pi(G_1) = G_2$. Checking a given $\pi$ is easy, but no polynomial-time algorithm is known for finding one in general. The prover knows $\pi$. Goldreich, Micali and Wigderson (1991) gave this protocol.

1. **Commit.** The prover picks a uniformly random relabelling $\sigma$ and sends $H = \sigma(G_1)$, a scrambled copy of the graph.
2. **Challenge.** The verifier picks $b \in \{1, 2\}$ at random.
3. **Respond.** If $b = 1$ the prover sends $\rho = \sigma$. If $b = 2$ it sends $\rho = \sigma \circ \pi^{-1}$, which first undoes $\pi$ and then applies $\sigma$.
4. **Verify.** The verifier accepts if $\rho(G_b) = H$.

![A sequence diagram. The prover knows pi with pi(G1) = G2; the verifier knows G1 and G2. The prover sends H = sigma(G1) for a random sigma, the verifier sends b = 1 or b = 2, the prover sends rho = sigma or rho = sigma after pi inverse, and the verifier checks rho(G_b) = H.](figures/gi-protocol.svg)

*Figure 4. One round of the graph-isomorphism proof. The scrambled graph H plays the role of the passage Alice walked into.*

An honest prover always passes: for $b = 2$, $\sigma(\pi^{-1}(G_2)) = \sigma(G_1) = H$. If the graphs are not isomorphic, $H$ can be isomorphic to at most one of them, so a cheater must decide in advance which challenge to prepare for and fails the other one: the soundness error is $1/2$ per round, and $2^{-k}$ after $k$ rounds. The verifier learns nothing, because $H$ is a uniformly random relabelling of $G_1$ (and hence of $G_2$) and $\rho$ is a uniformly random relabelling whichever $b$ was asked. Anyone can produce such a transcript without $\pi$ by choosing $b$ first, then a random $\sigma$, and sending $H = \sigma(G_b)$ and $\rho = \sigma$.

The program runs honest rounds, then a cheater, and then compares all real and simulated transcripts.

<details><summary>Full program: the protocol, a cheater and the simulator, with its output</summary>

```python title="gi_zk.py"
# Zero-knowledge proof of a graph isomorphism, on graphs with 6 vertices.
# For learning only; real systems use a vetted library.
import itertools
import random

N = 6
G1 = {frozenset(e) for e in [(0, 1), (1, 2), (2, 3), (3, 4), (4, 5), (1, 4), (0, 3), (2, 5), (1, 5)]}
pi = (3, 5, 0, 4, 1, 2)                    # the prover's secret: vertex v goes to pi[v]


def relabel(s, G):                         # the graph s(G): vertex v becomes s[v]
    return {frozenset(s[v] for v in e) for e in G}


G2 = relabel(pi, G1)                       # public: G1 and G2
inv = [pi.index(v) for v in range(N)]      # pi^-1
rng = random.Random(2026)                  # fixed seed: the run repeats


def honest_round():
    s = rng.sample(range(N), N)            # fresh random relabelling
    H = relabel(s, G1)                     # commit: send H
    b = rng.choice((1, 2))                 # challenge
    resp = s if b == 1 else [s[inv[v]] for v in range(N)]   # s after pi^-1
    return relabel(resp, G1 if b == 1 else G2) == H


def cheat_round():                          # no pi: bet on b, build H from that graph
    bet, s = rng.choice((1, 2)), rng.sample(range(N), N)
    H = relabel(s, G1 if bet == 1 else G2)
    b = rng.choice((1, 2))
    return relabel(s, G1 if b == 1 else G2) == H


print("G1 != G2:", G1 != G2, " edges:", len(G1))
print("honest prover, 20 rounds accepted:", sum(honest_round() for _ in range(20)))
wins = sum(cheat_round() for _ in range(100000))
print(f"cheater wins one round: {wins / 100000:.3f}")
print(f"cheater survives 20 rounds: 2^-20 = {2 ** -20:.2e}")

# Simulator: choose b first, then H = s(G_b). Same distribution as real transcripts?
perms = list(itertools.permutations(range(N)))
key = lambda H, b, s: (tuple(sorted(tuple(sorted(e)) for e in H)), b, tuple(s))
real = sorted(key(relabel(s, G1), b, s if b == 1 else [s[inv[v]] for v in range(N)])
              for s in perms for b in (1, 2))
fake = sorted(key(relabel(s, G1 if b == 1 else G2), b, s) for s in perms for b in (1, 2))
print("real and simulated transcripts identical:", real == fake, f"({len(real)} each)")
```

```text id="gi-out"
G1 != G2: True  edges: 9
honest prover, 20 rounds accepted: 20
cheater wins one round: 0.497
cheater survives 20 rounds: 2^-20 = 9.54e-07
real and simulated transcripts identical: True (1440 each)
```

</details>

With 6 vertices there are $6! = 720$ relabellings and 2 challenges, so 1440 transcripts of each kind; as multisets the real and the simulated ones are equal.

## Completeness, soundness and zero knowledge {#definitions}

The formal definition names the properties the two examples share. A **language** $L$ is the set of true statements, for example all pairs of isomorphic graphs.

> [!DEFINITION] Interactive proof and zero knowledge
> An interactive proof for $L$ is a pair $(P, V)$ of interacting algorithms, where $V$ runs in polynomial time in the security parameter $\lambda$.
> - **Completeness:** if $x \in L$ and the honest prover holds a witness, $V$ accepts with probability at least $1 - \mathrm{negl}(\lambda)$.
> - **Soundness:** if $x \notin L$, every prover $P^*$ makes $V$ accept with probability at most the soundness error $s$. Repeating the protocol drives the error below any negligible bound.
> - **Zero knowledge:** for every efficient verifier $V^*$ there is an efficient **simulator** $S$ that, given only $x$, outputs a transcript indistinguishable from the view of $V^*$ in a real interaction with $P$.

The simulator captures "nothing else is learned": anything $V^*$ could compute after talking to the prover, it could compute from the simulator's output, which needs only $x$. If soundness holds only against efficient provers, the protocol is called an **argument** rather than a proof; the A in SNARK and STARK stands for this weaker notion.

Zero knowledge comes in four strengths.

- **Perfect:** simulated and real transcripts have identical distributions. Graph isomorphism is perfect zero knowledge, as the program confirmed for an honest verifier.
- **Statistical:** the distributions differ by a negligible statistical distance.
- **Computational:** no efficient algorithm can tell the distributions apart. This is the most common kind in deployed systems.
- **Honest-verifier (HVZK):** a simulator exists only for a verifier that follows the protocol and draws its challenges truly at random. Many practical protocols, Schnorr's included, are only proved to be HVZK.

> [!DEEPER] Going deeper: simulating a dishonest verifier
> A dishonest verifier may choose $b$ as some function of $H$, so the simulator cannot simply pick $b$ first and hope. For graph isomorphism it guesses instead: it picks $b'$ and $\sigma$, computes $H = \sigma(G_{b'})$, and runs $V^*$ on $H$. If $V^*$ asks for $b'$, the simulator answers $\sigma$ and outputs the transcript; otherwise it rewinds $V^*$ and tries again. Since $H$ has the same distribution whatever $b'$ is, each try succeeds with probability $1/2$ and two tries are needed on average. The same trick fails for Schnorr's protocol with challenges drawn from a large $\mathbb{Z}_q$, because a guess is right only with probability $1/q$, which is why that protocol is proved only honest-verifier zero knowledge.

<Quiz id="q6" />

## Proofs of knowledge {#proof-of-knowledge}

For some statements, being true is not the interesting part. In a group of prime order every element $y$ has a discrete logarithm, so "$y$ has a discrete logarithm" is always true, and a proof of it says nothing. The useful claim is "I know $x$ with $g^x = y$". A **proof of knowledge** makes this precise.

> [!DEFINITION] Proof of knowledge and special soundness
> A protocol is a proof of knowledge if there is an efficient **extractor** that, given rewinding access to any prover that convinces the verifier with non-negligible probability, outputs a witness $w$. A three-move protocol has **special soundness** if any two accepting transcripts with the same first message and different challenges yield a witness.

Rewinding means the extractor runs the prover up to its first message, records it, and then restarts the prover from that point twice with two different challenges. A special-sound protocol gives the extractor its witness directly from the two answers. The graph-isomorphism protocol is one: from $\rho_1 = \sigma$ and $\rho_2 = \sigma \circ \pi^{-1}$ for the same $H$, the extractor computes $\pi = \rho_2^{-1} \circ \rho_1$. A prover who could answer both challenges must therefore have known $\pi$.

## Schnorr's protocol as a zero-knowledge proof {#schnorr}

Schnorr's identification protocol from the [signatures chapter](/schnorr-dsa-and-ecdsa#identification) is the standard zero-knowledge proof of knowledge of a discrete logarithm, with the commit, challenge and response shape of a **sigma protocol**. In a group of prime order $q$ generated by $g$, the statement is $y = g^x$.

1. The prover picks $k$ uniformly in $\mathbb{Z}_q$ and sends $A = g^k$.
2. The verifier sends a uniform challenge $c \in \mathbb{Z}_q$.
3. The prover sends $z = k + c x \bmod q$.
4. The verifier accepts if $g^z = A\, y^c$.

> [!THEOREM] Schnorr's protocol
> Schnorr's protocol is complete, special sound and honest-verifier zero knowledge.
> - Completeness: $g^z = g^{k + cx} = A\, y^c$.
> - Special soundness: accepting transcripts $(A, c, z)$ and $(A, c', z')$ with $c \ne c'$ give $x = (z - z')(c - c')^{-1} \bmod q$.
> - HVZK: the simulator picks $c$ and $z$ uniformly and sets $A = g^z y^{-c}$, and when $c$ is uniform these triples are distributed exactly like real ones.

The arithmetic is small enough to follow by hand in the subgroup of order $q = 11$ modulo $p = 23$, generated by $g = 4$, whose powers $4^1, \dots, 4^{11}$ are 4, 16, 18, 3, 12, 2, 8, 9, 13, 6, 1.

**A real run.** The secret is $x = 7$, so $y = 4^7 = 16384$, and $16384 \bmod 23 = 8$. The prover picks $k = 3$ and sends $A = 4^3 = 64 \equiv 18$. The verifier sends $c = 5$. The prover answers $z = 3 + 5 \cdot 7 = 38 \equiv 5 \pmod{11}$. The verifier checks

$$
\begin{aligned}
g^z &= 4^5 = 1024 \equiv 12,\\
A\, y^c &= 18 \cdot 8^5 \equiv 18 \cdot 16 = 288 \equiv 12,
\end{aligned}
$$

and accepts, since $12 = 12$.

**A simulated run.** The simulator does not know $x$. It picks $c = 5$ and $z = 5$ and solves for $A$. Since $8 \cdot 3 = 24 \equiv 1$, the inverse of 8 is 3, and $8^{-5} = 3^5 = 243 \equiv 13$. So

$$
A = g^z y^{-c} = 12 \cdot 13 = 156 \equiv 18 \pmod{23},
$$

and the simulated transcript $(18, 5, 5)$ is identical to the real one.

**Extraction.** If the same $A = 18$ is also answered for the challenge $c' = 2$, the response is $z' = (3 + 2 \cdot 7) \bmod 11 = 6$, and

$$
x = (5 - 6)(5 - 2)^{-1} \bmod 11 = 7 .
$$

The program checks the three runs and compares all 121 real transcripts, one per pair $(k, c)$, with all 121 simulated ones, one per pair $(c, z)$.

```python title="schnorr_zk.py"
# Schnorr's protocol as a zero-knowledge proof, in the order-11 subgroup mod 23.
# For learning only; real systems use a vetted library and a 256-bit group.
p, q, g = 23, 11, 4
x = 7                                   # the witness
y = pow(g, x, p)                        # the statement: y = g^x

k, c = 3, 5                             # a real run: nonce k, challenge c
A, z = pow(g, k, p), (k + c * x) % q
print("real:      (A, c, z) =", (A, c, z), " accepted:", pow(g, z, p) == A * pow(y, c, p) % p)

c, z = 5, 5                             # the simulator: pick c and z, no x needed
A = pow(g, z, p) * pow(y, -c, p) % p
print("simulated: (A, c, z) =", (A, c, z), " accepted:", pow(g, z, p) == A * pow(y, c, p) % p)

z2 = (k + 2 * x) % q                    # the same A answered for a second challenge
print("extracted x =", (5 - z2) * pow(5 - 2, -1, q) % q, "from z =", 5, "and z' =", z2)

real = sorted((pow(g, k, p), c, (k + c * x) % q) for k in range(q) for c in range(q))
fake = sorted((pow(g, z, p) * pow(y, -c, p) % p, c, z) for c in range(q) for z in range(q))
print("all", len(real), "real transcripts equal all simulated ones:", real == fake)
```

```text id="schnorr-out"
real:      (A, c, z) = (18, 5, 5)  accepted: True
simulated: (A, c, z) = (18, 5, 5)  accepted: True
extracted x = 7 from z = 5 and z' = 6
all 121 real transcripts equal all simulated ones: True
```

The extraction line is also a warning: a prover who reuses a nonce $k$ for two challenges hands over exactly what the extractor needs, which is how [nonce reuse breaks signatures](/schnorr-dsa-and-ecdsa#nonce-reuse). And the simulator works only because it chooses $c$ before $A$. A verifier who computes its challenge from $A$ obtains a transcript the simulator cannot reproduce, which is the honest-verifier caveat and the starting point of the next section.

<Quiz id="q7" />

## Fiat-Shamir: replacing the verifier with a hash {#fiat-shamir}

Interactive proofs need the verifier online, and their transcripts convince nobody else. Amos Fiat and Adi Shamir observed in 1986 that in a public-coin protocol, where the verifier's only job is to send random challenges, a hash function can play the verifier. The prover computes

$$
c = H(\text{statement} \,\|\, A)
$$

itself and publishes $(A, z)$. Anyone can recompute $c$ and run the verifier's check, so the proof is **non-interactive** (a NIZK) and, unlike the interactive one, transferable. Adding a message gives Schnorr signatures, $c = H(A \,\|\, y \,\|\, m)$, as the [signatures chapter](/schnorr-dsa-and-ecdsa#fiat-shamir) showed.

The transform applies to any sigma protocol. Its security is argued in the random-oracle model, where a prover cannot predict $c$ before fixing $A$, and the extractor rewinds the prover and reprograms the oracle to obtain a second challenge for the same $A$ (the forking lemma of Pointcheval and Stern, 2000). Three cautions apply.

- **Hash everything.** The hash must cover the statement and, for signatures, the message. If $y$ is left out ("weak Fiat-Shamir"), a cheater can pick $A$ and $z$ first, compute $c = H(A)$, and then solve for a statement $y = (g^z A^{-1})^{1/c}$ that the proof fits, without knowing its logarithm.
- **The random oracle is an idealisation.** Goldwasser and Kalai (2003) built a contrived three-move protocol that is secure interactively but insecure under Fiat-Shamir with every concrete hash function. Their example does not touch standard protocols such as Schnorr's, and SHA-256 and SHA-3 are used in practice.
- **Small challenges can be ground down.** In the interactive protocol a cheater gets one guess per live round. With Fiat-Shamir the cheater can try one commitment after another offline until the hash happens to give the challenge they prepared for.

The program shows the last point in the toy group of order 11, where only 11 challenges exist.

```python title="fs_grind.py"
# Fiat-Shamir in the order-11 group: the challenge is a hash, so a cheater can grind.
# For learning only; real systems use a vetted library and a 256-bit group.
import hashlib
import random

p, q, g, y = 23, 11, 4, 8                 # statement: y = g^x


def challenge(*parts):                    # c = H(g, y, A) reduced mod q
    data = "|".join(map(str, parts)).encode()
    return int.from_bytes(hashlib.sha256(data).digest(), "big") % q


def verify(y, A, z):
    return pow(g, z, p) == A * pow(y, challenge(g, y, A), p) % p


x, k = 7, 3                               # the honest prover knows x
A = pow(g, k, p)
z = (k + challenge(g, y, A) * x) % q
print("honest proof (A, z) =", (A, z), " c =", challenge(g, y, A), " valid:", verify(y, A, z))
rng = random.Random(4)                    # fixed seed: the run repeats


def forge():                              # no x: guess c and z, solve for A, test the hash
    for tries in range(1, 10**6):
        c, z = rng.randrange(q), rng.randrange(q)
        A = pow(g, z, p) * pow(y, -c, p) % p
        if challenge(g, y, A) == c:
            return A, z, tries


A, z, tries = forge()
print("forged proof (A, z) =", (A, z), "after", tries, "hashes, valid:", verify(y, A, z))
print(f"average over 2000 forgeries: {sum(forge()[2] for _ in range(2000)) / 2000:.1f} hashes")
```

```text id="fs-out"
honest proof (A, z) = (18, 8)  c = 7  valid: True
forged proof (A, z) = (12, 1) after 4 hashes, valid: True
average over 2000 forgeries: 10.9 hashes
```

Each attempt succeeds with probability $1/11$, so a forgery costs about 11 hashes. In general a non-interactive proof with soundness error $s$ can be forged with about $1/s$ hash evaluations, so its challenge space must be as large as the security level, $2^{128}$ or more. A 256-bit group gives that automatically.

## Where zero-knowledge proofs are used {#deployments}

- **Private payments.** Zcash's shielded transactions carry zk-SNARKs that prove a transfer is valid without revealing sender, receiver or amount. A Groth16 proof on the BLS12-381 curve is 192 bytes and verifies in milliseconds.
- **Anonymous credentials.** A holder proves an attribute, such as being over 18 or a citizen of some country, without revealing the name, birth date or anything else on the credential.
- **Verifiable computation.** A server proves that it ran a computation correctly, so the client need not rerun it. Zero-knowledge rollups on Ethereum post one proof for a whole batch of transactions and secure billions of dollars this way.
- **Identification.** Schnorr's protocol and its relatives, such as the Guillou-Quisquater scheme (1988), let early smart cards prove possession of a key without sending it. FIDO2 and WebAuthn take another route: the authenticator signs a fresh server challenge with an ordinary signature.

Large statements are proved with general-purpose systems that compile a computation into a circuit. Two families dominate, and a later chapter explains how they work. The table gives orders of magnitude only; real numbers depend on the circuit and the implementation.

| | SNARK | STARK |
|---|---|---|
| Name | Succinct Non-interactive ARgument of Knowledge | Scalable Transparent ARgument of Knowledge |
| Setup | Groth16 per circuit; PLONK universal; Halo 2 none | none (transparent) |
| Proof size | about 200 bytes | about 50 to 200 KB |
| Verification | about 3 ms | about 10 to 50 ms |
| Assumptions | pairings or discrete logarithms | hash functions only |
| Quantum attacks | broken (Halo 2 as well) | believed resistant |
| Prover cost | dominated by multi-exponentiations | cheaper per step, larger trace |
| Examples | Groth16, PLONK, Halo 2 | Starknet's S-two prover |

Starknet replaced its earlier STARK prover, Stone, with S-two in November 2025. Halo 2 avoids pairings but still rests on discrete logarithms, so a quantum computer running Shor's algorithm would break it as well.

## Trusted setup {#trusted-setup}

Groth's SNARK (2016), still the smallest in common use, needs a **structured reference string**: public proving and verification keys computed from secret random values. Whoever knows those values can prove false statements undetectably, so the values, nicknamed toxic waste, must be destroyed.

A **setup ceremony** spreads that trust. Each participant in turn mixes fresh secret randomness into the parameters and then destroys it. The result is secure if at least one participant destroyed their contribution honestly, which is called **1-of-$N$ trust**: an attacker has to corrupt every one of the $N$ participants.

- Zcash's first ceremony in October 2016 had six participants in separate locations, working on air-gapped computers that were destroyed afterwards. One participant, Peter Todd, burned his compute node with a propane torch.
- For the Sapling upgrade, the first phase, called Powers of Tau, ran from November 2017 to April 2018 and was open to anyone; it collected 87 contributions.

Later systems reduce or remove the trust. PLONK (2019) has a **universal and updatable** setup: one ceremony serves every circuit up to a size bound, and anyone can add a contribution later. Halo 2 replaces the pairing-based polynomial commitment with an inner-product argument and needs no trusted setup at all. STARKs (Ben-Sasson and coauthors, 2018) use only hash functions and public randomness, which is what "transparent" means.

<Quiz id="q8" />

## A last exercise: opening a Pedersen commitment twice {#last-exercise}

Work in the subgroup of order $q = 11$ modulo $p = 23$ with $g = 4$, and let $h = 9$. From the table of powers, $h = 4^8$, so the trapdoor is $t = 8$. Alice commits to $m = 3$ with $r = 2$. Compute her commitment $C$, then find the $r'$ that opens the same $C$ as $m' = 5$, and check your answer. What does the exercise say about who may choose $h$?

> [!SOLUTION] Show solution
> 1. Since $9 = 4^8$, $C = 4^{3} \cdot 9^{2} = 4^{3 + 8 \cdot 2} = 4^{19}$, and $19 \bmod 11 = 8$, so $C = 4^8 = 9$. Directly: $4^3 = 64 \equiv 18$ and $9^2 = 81 \equiv 12$, and $18 \cdot 12 = 216 \equiv 9 \pmod{23}$.
> 2. An opening $(m', r')$ works if the exponents agree modulo 11:
>
>    $$
>    m + t r \equiv m' + t r' \pmod{11}.
>    $$
>
> 3. With the numbers, $3 + 16 = 19 \equiv 8$, so $5 + 8 r' \equiv 8$ and $8 r' \equiv 3$. The inverse of 8 modulo 11 is 7, since $8 \cdot 7 = 56 = 5 \cdot 11 + 1$. So $r' = 3 \cdot 7 = 21 \equiv 10$.
> 4. Check: $4^{5} \cdot 9^{10} = 4^{5 + 80} = 4^{85}$, and $85 \bmod 11 = 8$, so the result is again $4^8 = 9 = C$.
> 5. Whoever knows $\log_g h$ can open any commitment to any value. The generator $h$ must therefore come from a process that gives nobody its logarithm, such as hashing a public label into the group. In the other direction, Alice's two openings $(3, 2)$ and $(5, 10)$ reveal the trapdoor to anyone: $(3 - 5)(10 - 2)^{-1} = -2 \cdot 7 = -14 \equiv 8 \pmod{11}$.
