---
title: "Secret Sharing and the Multi-Party Computation Problem"
slug: "secret-sharing-and-the-mpc-problem"
date: "2026-12-24"
updated: "2026-12-24"
description: "How to split a secret so that only large enough groups can rebuild it, how to check a dealer and refresh shares, and the question that grows out of it: computing on private inputs that nobody reveals, with garbled circuits, oblivious transfer and what it costs today."
tags: [cryptography, secret-sharing, shamir, lagrange-interpolation, verifiable-secret-sharing, mpc, garbled-circuits, oblivious-transfer]
series: "cryptography"
series_order: 63
teaches: [crypto-secret-sharing-goal, crypto-shamir-secret-sharing, crypto-lagrange-reconstruction, crypto-shamir-perfect-secrecy, crypto-access-structures, crypto-additive-secret-sharing, crypto-replicated-secret-sharing, crypto-threshold-choice, crypto-proactive-secret-sharing, crypto-pedersen-vss, crypto-secret-sharing-uses, crypto-mpc-definition, crypto-millionaires-problem, crypto-ideal-real-simulation, crypto-semi-honest-and-malicious, crypto-honest-and-dishonest-majority, crypto-garbled-circuit-idea, crypto-ot-preview, crypto-gmw-bgw-preview, crypto-mpc-deployments, crypto-garbled-aes-cost, crypto-mpc-versus-fhe]
mentions: [crypto-feldman-vss, crypto-pedersen-dkg, crypto-dkg-bias-gjkr, crypto-pedersen-commitment, crypto-threshold-signature-definition, crypto-zk-simulator, crypto-oblivious-transfer, crypto-ot-extension, crypto-free-xor, crypto-half-gates, crypto-beaver-triples, crypto-differential-privacy, crypto-private-set-intersection, crypto-fhe, crypto-reed-solomon]
prerequisites: [finite-fields, gcd-and-modular-inverses, groups-for-cryptography, threshold-and-multi-signatures, commitments-and-zero-knowledge-proofs]
merged_from: []
---

Three hospitals want to know how many of their patients have a rare condition, and none of them may show its records to the others. A company wants a signing key that no single employee can use. Both problems start the same way: a value is split into pieces that are useless alone and useful together. This chapter builds that tool, **secret sharing**, and then asks the larger question it opens. Can parties who do not trust each other compute any function of their private inputs and learn only the result? That question is **secure multi-party computation (MPC)**. The chapter answers it in outline with garbled circuits and oblivious transfer, and closes with what MPC costs on real networks.

**Prerequisites:** [prime fields](/finite-fields#prime-fields), [modular inverses](/gcd-and-modular-inverses#inverse), [discrete logarithms](/groups-for-cryptography#dlp), [Pedersen commitments](/commitments-and-zero-knowledge-proofs#pedersen), and [threshold signatures](/threshold-and-multi-signatures#definition), which used a little of Shamir's scheme already.

## Splitting a secret among n people {#goal}

Suppose a 128-bit master key must survive the loss of a laptop and must also not be usable by one rogue administrator. Giving each of two people one half of the key fails on both counts. Losing either half loses the key, and each half tells its holder 64 of the 128 bits, so a brute-force search drops from $2^{128}$ keys to $2^{64}$.

What we want instead is a dealer who holds a secret $s$ and hands $n$ holders one **share** each, so that

- any group of at least $t$ holders can rebuild $s$, and
- any group of fewer than $t$ holders learns nothing at all about $s$.

Such a method is a $(t, n)$ **threshold secret-sharing scheme**. "Nothing at all" is meant literally: the shares of a small group must have the same distribution whatever the secret is, so not even one bit of $s$ leaks.

## Shamir's scheme: the secret on a polynomial {#shamir}

Adi Shamir gave the classic construction in 1979. It rests on a fact from school geometry: two points fix a line, but one point lies on a line with every possible intercept. More generally, $t$ points fix a polynomial of degree at most $t - 1$, and $t - 1$ points do not.

> [!DEFINITION] Shamir's threshold scheme
> Work in a prime field $\mathbb{F}_p$ with $p > \max(s, n)$. The dealer picks $a_1, \dots, a_{t-1}$ uniformly at random from $\mathbb{F}_p$ and forms
> $$f(x) = s + a_1 x + a_2 x^2 + \dots + a_{t-1} x^{t-1}.$$
> Holder $i$, for $i = 1, \dots, n$, receives the share $(i, f(i))$. The secret is the constant term, $s = f(0)$.

The prime must exceed $s$ so that the secret is a field element, and it must exceed $n$ so that the evaluation points $1, \dots, n$ are distinct and nonzero modulo $p$. The point $x = 0$ is reserved because $f(0)$ is the secret itself.

Take a $(2, 3)$ scheme over $\mathbb{F}_{17}$ with secret $s = 11$. The dealer needs one random coefficient and draws $a_1 = 7$, so $f(x) = 11 + 7x \bmod 17$. The three shares are

$$
\begin{aligned}
f(1) &= 18 \equiv 1,\\
f(2) &= 25 \equiv 8,\\
f(3) &= 32 \equiv 15,
\end{aligned}
$$

that is, $(1, 1)$, $(2, 8)$ and $(3, 15)$.

![A coordinate plane with x from 0 to 3 and y from 0 to 32. A solid line rises from 11 at x = 0 through the points (1, 18), (2, 25) and (3, 32), drawn as dots and labelled as the shares before reduction. A dashed line starts at 5 on the y axis and also passes through (1, 18). Labels say: the solid line has secret 11, the dashed line has secret 5, and one share alone fits both.](figures/shamir-line.svg)

*Figure 1. The line $11 + 7x$ before reducing modulo 17. A second line, $5 + 13x$, passes through the first share with a different intercept, so one share fits any secret; two shares fix the line.*

The figure draws the line over the integers, where pictures make sense. The shares that holders actually receive are the reduced values 1, 8 and 15, and all arithmetic, including the rebuilding below, is done modulo 17.

## Rebuilding with Lagrange interpolation {#lagrange}

Holders who rebuild the secret do not need the whole polynomial, only its value at 0. Given $t$ shares $(x_1, y_1), \dots, (x_t, y_t)$, Lagrange's formula evaluated at 0 gives it directly:

$$
\begin{aligned}
s = f(0) &= \sum_{i=1}^{t} y_i \lambda_i,\\
\lambda_i &= \prod_{j \ne i} \frac{x_j}{x_j - x_i} \pmod p .
\end{aligned}
$$

Each $\lambda_i$ is the value at $x = 0$ of the polynomial $\prod_{j \ne i} (x - x_j)/(x_i - x_j)$, which is 1 at $x_i$ and 0 at every other $x_j$, so the sum is a polynomial of degree at most $t - 1$ through all $t$ shares. The divisions are multiplications by [inverses modulo $p$](/gcd-and-modular-inverses#inverse).

Rebuild the example from the shares $(1, 1)$ and $(3, 15)$. The coefficients are $\lambda_1 = 3/(3 - 1) = 3 \cdot 2^{-1}$ and $\lambda_3 = 1/(1 - 3) = (-2)^{-1}$. Since $2 \cdot 9 = 18 \equiv 1$, we have $2^{-1} = 9$ and $(-2)^{-1} = -9 \equiv 8$. Then

$$
\begin{aligned}
s &= 1 \cdot 3 \cdot 9 + 15 \cdot 1 \cdot 8\\
&= 27 + 120 = 147 \equiv 11 \pmod{17}.
\end{aligned}
$$

The program below does the same for every pair of shares. Like every program in this chapter it is a toy for learning; real systems use a vetted library and draw their random values from a cryptographic generator.

```python title="shamir.py"
# Shamir (2, 3) sharing of the secret 11 over F_17, rebuilt from every pair.
# For learning only; real systems draw coefficients with `secrets`.
P, S, A1 = 17, 11, 7                    # field, secret, random coefficient


def f(x):
    return (S + A1 * x) % P


def rebuild(pts):                       # Lagrange interpolation at x = 0
    s = 0
    for xi, yi in pts:
        lam = 1
        for xj, _ in pts:
            if xj != xi:
                lam = lam * xj * pow(xj - xi, -1, P) % P
        s = (s + yi * lam) % P
    return s


shares = [(x, f(x)) for x in (1, 2, 3)]
print("shares:", shares, " 2^-1 mod 17 =", pow(2, -1, P))
for pair in [(0, 1), (0, 2), (1, 2)]:
    pts = [shares[i] for i in pair]
    print("from", pts, "->", rebuild(pts))
lines = [(c, a) for c in range(P) for a in range(P) if (c + a) % P == 1]
print("lines through (1, 1):", len(lines), " secrets:", len({c for c, a in lines}))
```

```text id="shamir-out"
shares: [(1, 1), (2, 8), (3, 15)]  2^-1 mod 17 = 9
from [(1, 1), (2, 8)] -> 11
from [(1, 1), (3, 15)] -> 11
from [(2, 8), (3, 15)] -> 11
lines through (1, 1): 17  secrets: 17
```

The last line checks the other half of the promise by brute force. Of the 289 lines $c + a x$ over $\mathbb{F}_{17}$, exactly 17 pass through the share $(1, 1)$, and their intercepts are all 17 possible secrets, one each. For a candidate secret $s'$ the line is $s' + (1 - s')x$; the dashed line of Figure 1 is the case $s' = 5$, whose slope $1 - 5 = -4 \equiv 13$ matches the drawing.

<Quiz id="q1" />

## Fewer than t shares reveal nothing {#perfect-secrecy}

The brute-force count generalises to a theorem, and the theorem is what makes Shamir's scheme more than a clever encoding.

> [!THEOREM] Perfect secrecy of Shamir sharing
> For any set of at most $t - 1$ holders, the joint distribution of their shares is the same for every secret $s \in \mathbb{F}_p$. The shares are statistically independent of $s$, so even an adversary with unlimited computing power learns nothing from them.

> [!PROOF]
> It is enough to take exactly $t - 1$ holders, since fewer shares carry less information. Fix their points $x_1, \dots, x_{t-1}$ and any values $y_1, \dots, y_{t-1}$. For a candidate secret $s'$, the $t$ points $(0, s'), (x_1, y_1), \dots, (x_{t-1}, y_{t-1})$ have distinct $x$ coordinates, so exactly one polynomial of degree at most $t - 1$ passes through them. The dealer chooses its $t - 1$ coefficients uniformly, so each polynomial with constant term $s'$ is chosen with probability $p^{-(t-1)}$. The shares therefore equal $y_1, \dots, y_{t-1}$ with probability $p^{-(t-1)}$, and this number does not depend on $s'$.

Three details of the statement matter in practice.

- "Degree $t - 1$" means degree **at most** $t - 1$. The random top coefficient may be 0, and the proof counts those polynomials too; insisting on a nonzero top coefficient would leak a little about $s$.
- Over the real numbers of Figure 1 infinitely many lines pass through one point. Over $\mathbb{F}_p$ there are exactly $p$ of them, one for each secret, which is what the count above shows.
- The guarantee is information-theoretic. No assumption such as the hardness of discrete logarithms is involved, so no future algorithm or quantum computer weakens it.

The theorem also has limits. It says nothing about a dealer who hands out shares from different polynomials, or about a holder who submits a false share when the group rebuilds. Plain Shamir sharing offers no protection against either; the section on [verifiable sharing](#vss) repairs the first.

<Quiz id="q2" />

## Thresholds, additive and replicated sharing {#access-structures}

The family of groups allowed to rebuild a secret is called the **access structure**. For a $(t, n)$ threshold scheme it contains every set of at least $t$ holders. With five holders and threshold three there are $\binom{5}{3} = 10$ minimal qualified sets, the triples. Adding the 5 sets of four and the 1 set of all five gives $10 + 5 + 1 = 16$ qualified sets in all, and every pair or single holder learns nothing.

![Five holders P1 to P5 placed on a circle. P1, P3 and P4 are drawn in a filled colour with a shaded triangle between them, and the label below says the filled holders form a qualified set. A side panel lists: 10 triples can rebuild; with larger sets, 16 qualified sets in all; any 2 or fewer learn nothing.](figures/threshold-3-of-5.svg)

*Figure 2. A $(3, 5)$ threshold. Any triple, such as $P_1, P_3, P_4$, can rebuild the secret.*

Two simpler schemes appear inside many MPC protocols.

**Additive sharing** is an $(n, n)$ scheme. The dealer picks $s_1, \dots, s_{n-1}$ at random and sets $s_n = s - (s_1 + \dots + s_{n-1}) \bmod p$, so that $s = s_1 + \dots + s_n \bmod p$. All $n$ shares are needed: any $n - 1$ of them are uniformly random whatever $s$ is. Its great advantage is linearity. If every party holds a share of $x$ and a share of $y$, then adding its two shares gives it a share of $x + y$ without any message being sent. Protocols such as GMW and SPDZ, treated in depth later in the series, compute on additive shares in exactly this way.

**Replicated sharing** gives one party several additive shares. For a $(2, 3)$ threshold, split $s$ into three additive shares $s_1, s_2, s_3$ and give party $P_i$ every share except $s_i$. Any two parties together hold all three shares, while a single party misses one and learns nothing. This idea goes back to Ito, Saito and Nishizeki in 1987 and is the basis of several fast three-party systems.

```python title="additive.py"
# Additive (3, 3) sharing, addition on shares, and replicated (2, 3) sharing.
# For learning only: seeded so the output repeats; real code uses `secrets`.
import random

P = 101
rng = random.Random(2026)


def share(s, n):
    r = [rng.randrange(P) for _ in range(n - 1)]
    return r + [(s - sum(r)) % P]


a, b = share(30, 3), share(45, 3)
print("shares of 30:", a, " shares of 45:", b)
c = [(x + y) % P for x, y in zip(a, b)]          # each party adds its own two
print("local sums:", c, "-> open", sum(c) % P)

held = {1: (2, 3), 2: (1, 3), 3: (1, 2)}         # replicated: P_i lacks s_i
for u, v in [(1, 2), (1, 3), (2, 3)]:
    have = sorted(set(held[u]) | set(held[v]))
    names = " ".join(f"s{i}" for i in have)
    print(f"P{u}+P{v} hold {names} -> {sum(a[i - 1] for i in have) % P}")
print("P1 alone holds", [a[i - 1] for i in held[1]], "and misses s1")
```

```text id="additive-out"
shares of 30: [15, 40, 76]  shares of 45: [64, 65, 17]
local sums: [79, 4, 93] -> open 75
P1+P2 hold s1 s2 s3 -> 30
P1+P3 hold s1 s2 s3 -> 30
P2+P3 hold s1 s2 s3 -> 30
P1 alone holds [40, 76] and misses s1
```

The parties never saw 30 or 45, yet opening their local sums gives $30 + 45 = 75$. Multiplication is harder, because the product of two shares is not a share of the product; that problem drives most of the MPC protocols in later chapters.

Choosing $t$ and $n$ is a design decision that balances availability against the risk of collusion. The table lists common choices; they are conventions that illustrate the trade-off rather than any standard.

| Use | $(t, n)$ | Reasoning |
|---|---|---|
| Personal wallet backup | $(2, 3)$ | survives the loss of one share |
| Corporate signing key | $(3, 5)$ | a quorum must agree; two may be absent |
| Certificate authority root key | $(4, 7)$ | security plus shares in several locations |
| Two-person rule for a critical action | $(2, 2)$ | neither person can act alone |

<Quiz id="q3" />

## Refreshing shares against a slow attacker {#proactive}

A root key may live for twenty years. An attacker who steals one share a year from a $(3, 5)$ scheme holds three shares, and the key, after three years, even though no single break-in ever gave away more than one share. **Proactive secret sharing** (Herzberg, Jarecki, Krawczyk and Yung, 1995) defends against this slow accumulation by re-randomising the shares at fixed intervals while keeping the secret.

The refresh uses a random polynomial $g$ of degree at most $t - 1$ with **zero constant term**. Each holder replaces its share $f(i)$ by $f(i) + g(i)$. The new shares lie on $f + g$, a fresh random polynomial with the same constant term $s$ and the same degree bound. Shares from before the refresh do not combine with shares from after it, so the attacker must now corrupt $t$ holders within one refresh period. In a real protocol no single party picks $g$: every holder deals a sharing of zero, and each holder adds all the sub-shares it receives.

Refresh the running example with $g(x) = 5x$. The new shares are $1 + 5 = 6$, $8 + 10 = 18 \equiv 1$ and $15 + 15 = 30 \equiv 13$, which lie on $11 + 12x$. Any two new shares still give 11, but an old share $(1, 1)$ combined with the new share $(2, 1)$ gives the constant line 1, a wrong secret.

<details><summary>Full program</summary>

```python title="refresh.py"
# Proactive refresh of the (2, 3) sharing of 11 over F_17.
# For learning only; real refresh protocols also verify every sub-share.
P = 17
old = {1: 1, 2: 8, 3: 15}                        # shares of f(x) = 11 + 7x
R = 5                                            # g(x) = 0 + 5x, zero constant term
new = {i: (y + R * i) % P for i, y in old.items()}


def rebuild(pts):                                # Lagrange interpolation at 0
    s = 0
    for xi, yi in pts:
        lam = 1
        for xj, _ in pts:
            if xj != xi:
                lam = lam * xj * pow(xj - xi, -1, P) % P
        s = (s + yi * lam) % P
    return s


print("new shares:", new, " new slope:", (7 + R) % P)
print("new pair (1, 3) ->", rebuild([(1, new[1]), (3, new[3])]))
print("old 1 + new 2   ->", rebuild([(1, old[1]), (2, new[2])]))
print("old 3 + new 1   ->", rebuild([(3, old[3]), (1, new[1])]))
```

```text id="refresh-out"
new shares: {1: 6, 2: 1, 3: 13}  new slope: 12
new pair (1, 3) -> 11
old 1 + new 2   -> 1
old 3 + new 1   -> 10
```

</details>

If the refresh polynomial had a nonzero constant term, the secret itself would change; if its degree were larger than $t - 1$, the new shares would no longer lie on a polynomial that $t$ holders can rebuild.

## Catching a cheating dealer {#vss}

So far the dealer has been honest. A dishonest dealer can give holders shares that lie on no common polynomial of degree at most $t - 1$, so that different groups rebuild different secrets, or none, and nobody can say who is at fault. **Verifiable secret sharing (VSS)**, introduced by Chor, Goldwasser, Micali and Awerbuch in 1985, lets every holder check its share the moment it arrives.

**Feldman's scheme**, met in the [threshold-signature chapter](/threshold-and-multi-signatures#dkg), publishes $C_j = g^{a_j}$ for every coefficient (with $a_0 = s$) in a group where discrete logarithms are hard, and holder $i$ accepts its share $y_i$ only if $g^{y_i} = \prod_{j=0}^{t-1} C_j^{\,i^j}$. A dealer whose share fails is caught and can be accused in public. The weakness is $C_0 = g^s$. It hides $s$ only computationally, and when $s$ has low entropy, such as a four-digit PIN, an observer simply computes $g^{s'}$ for all 10,000 candidates and compares.

**Pedersen's scheme** (Torben Pedersen, 1991) closes that gap with a second random polynomial $f'(x) = a'_0 + a'_1 x + \dots$ and a second generator $h$ whose discrete logarithm to base $g$ nobody knows. The dealer publishes [Pedersen commitments](/commitments-and-zero-knowledge-proofs#pedersen) to the coefficient pairs and sends each holder two values:

$$
\begin{aligned}
C_j &= g^{a_j} h^{a'_j}, \\
(y_i, y'_i) &= (f(i), f'(i)), \\
\text{check: } g^{y_i} h^{y'_i} &= \prod_{j=0}^{t-1} C_j^{\,i^j}.
\end{aligned}
$$

Pedersen commitments are perfectly hiding, so the published values reveal nothing about $s$ even to an unbounded observer. Binding is computational: a dealer who knew $\log_g h$ could open the commitments to other polynomials, which is why $h$ must be generated so that nobody knows it.

The program runs both checks on the running example in a toy group: the 17 elements of order dividing 17 among the integers modulo 103, with $g = 2^6 = 64$, $h = 3^6 \bmod 103 = 8$ and the blinding line $f'(x) = 4 + 9x$.

```python title="vss.py"
# Feldman and Pedersen checks for the (2, 3) sharing of 11 over F_17,
# in the subgroup of order 17 of the integers mod 103.
# For learning only: the group is tiny; real systems use a vetted library.
p, q = 103, 17
g, h = pow(2, 6, p), pow(3, 6, p)               # two elements of order 17
f, fb = (11, 7), (4, 9)                         # secret line, blinding line
ev = lambda c, x: (c[0] + c[1] * x) % q
C = [pow(g, a, p) * pow(h, b, p) % p for a, b in zip(f, fb)]
print("g, h =", (g, h), " Pedersen commitments C =", C)


def ok(i, y, yb):                               # party i checks its pair
    return pow(g, y, p) * pow(h, yb, p) % p == C[0] * pow(C[1], i, p) % p


for i in (1, 2, 3):
    print(f"party {i}: share ({ev(f, i)}, {ev(fb, i)}) passes", ok(i, ev(f, i), ev(fb, i)))
print("party 3 handed 14 instead of 15 passes", ok(3, 14, ev(fb, 3)))
F0 = pow(g, 11, p)                              # Feldman publishes g^s
print("Feldman g^s =", F0, " brute force finds s =", [s for s in range(q) if pow(g, s, p) == F0])
openings = [(s, r) for s in range(q) for r in range(q) if pow(g, s, p) * pow(h, r, p) % p == C[0]]
print("openings of C[0]:", len(openings), " distinct secrets:", len({s for s, r in openings}))
```

```text id="vss-out"
g, h = (64, 8)  Pedersen commitments C = [76, 9]
party 1: share (1, 13) passes True
party 2: share (8, 5) passes True
party 3: share (15, 14) passes True
party 3 handed 14 instead of 15 passes False
Feldman g^s = 14  brute force finds s = [11]
openings of C[0]: 17  distinct secrets: 17
```

The last two lines show the difference between the schemes. Feldman's $g^s = 14$ gives the secret away to a search over 17 values. Pedersen's $C_0 = 76$ can be opened in 17 ways, one for each possible secret, so it says nothing about which one the dealer used. In the toy group the search is trivial for $h$ as well; in a real group of about $2^{256}$ elements nobody can find $\log_g h$.

**Where shares are used.** A company can split a master key $(3, 5)$ among five executives: any three can recover it, no one can act alone, and two shares may be lost. [Threshold signatures](/threshold-and-multi-signatures#definition) go further and never rebuild the key: $t$ holders each produce a partial signature, and the parts combine into one ordinary signature. [Distributed key generation](/threshold-and-multi-signatures#dkg) removes the dealer altogether, since every party deals its own random polynomial and the joint key is the sum of their constant terms, which no one ever computes; its known pitfall is that a rushing adversary can [bias the key](/threshold-and-multi-signatures#gjkr). Cryptocurrency custodians use these tools, with threshold ECDSA or Schnorr signing, so that no single server or employee can move funds.

<Quiz id="q4" />

## The multi-party computation problem {#mpc}

Secret sharing protects a value at rest. MPC protects a computation. In 1982 Andrew Yao asked how two millionaires can find out who is richer without revealing their wealth: Alice holds $x_1$, Bob holds $x_2$, and they want the bit

$$
f(x_1, x_2) = [x_1 > x_2],
$$

which is 1 if Alice is richer and 0 otherwise. In general, $n$ parties hold private inputs $x_1, \dots, x_n$, and each party $i$ should learn its output $f_i(x_1, \dots, x_n)$ and nothing else. With a trusted third party this is easy: everybody sends it their input and it announces the results. MPC replaces that third party with a protocol among the parties themselves.

The surprise of the 1980s was that this is possible for every function. Yao showed in 1986 that two parties can securely evaluate any function given as a Boolean circuit of polynomial size, and Goldreich, Micali and Wigderson (GMW) extended the result to $n$ parties in 1987.

"Nothing else" needs care, because the output itself carries information. When the millionaires learn that Alice is richer, Bob knows that $x_1 > x_2$, a fact about Alice's wealth. MPC promises only that the protocol reveals nothing beyond what the output already implies.

**The ideal and the real world.** The precise definition imagines two settings. In the **ideal world** an incorruptible referee, the trusted party of Figure 3, collects every input, computes $f$ and gives each party its own output. In the **real world** they run the protocol $\Pi$ with each other. A protocol is secure if anything an adversary can achieve in the real world, it could also achieve in the ideal world, where by construction nothing leaks.

![Two panels, one above the other, separated by an approximately-equal sign. The top panel, labelled real world, shows P1 holding x1 and P2 holding x2 exchanging messages of protocol Pi, with an adversary box reading P2's view. The bottom panel, labelled ideal world, shows P1 and P2 sending x1 and x2 up to a trusted party computing f, which sends f1 back to P1 and f2 back to P2; a simulator S sits beside P2 and sees only x2 and f2.](figures/ideal-real.svg)

*Figure 3. Security as indistinguishability. Whatever the adversary sees in the real protocol, a simulator in the ideal world can produce from the corrupted party's input and output alone.*

> [!DEFINITION] Secure computation (informal)
> A protocol $\Pi$ securely computes $f$ when each adversary $\mathcal{A}$ attacking the protocol can be matched by an adversary $\mathcal{S}$ attacking the ideal world, called the **simulator**, such that the outputs of the two worlds (the adversary's view together with the honest parties' outputs) are computationally indistinguishable.

The simulator receives only the corrupted parties' inputs and outputs. If it can nevertheless produce a transcript that looks like a real run, then the real transcript cannot contain anything more, because whatever is in it could be rebuilt from those values. This is the same simulation idea that defines [zero knowledge](/commitments-and-zero-knowledge-proofs#definitions), applied to a whole computation.

## Who the adversary is {#adversaries}

The definition is only as strong as the adversary it quantifies over, and two choices describe that adversary.

**How corrupted parties behave.** A **semi-honest** (honest-but-curious) party follows the protocol exactly but studies everything it sees. A **malicious** party may deviate in any way: send wrong messages, use inconsistent inputs or stop halfway. Semi-honest security is much easier to achieve. Malicious security is the stronger target and usually needs extra tools; the GMW compiler, for example, makes every party prove in zero knowledge that each message follows the protocol, which is correct but costly.

**How many parties are corrupted.** In this section and in the MPC chapters that follow, $t$ counts **corrupted parties**, which changes its meaning from the sections on secret sharing. In that convention values are shared on polynomials of degree $t$, so $t + 1$ shares rebuild. An **honest majority** means $t < n/2$; a **dishonest majority** allows up to $t = n - 1$ corrupted parties, which includes every two-party protocol.

The threshold decides what is possible. With an honest majority, protocols can be information-theoretically secure and are usually more efficient; BGW and the related work of Chaum, Crépeau and Damgård (both 1988) achieve this. With a dishonest majority, computational assumptions are unavoidable: general MPC in that setting implies oblivious transfer. Fairness is lost too. Cleve proved in 1986 that without an honest majority one cannot guarantee that the honest parties receive the output whenever the adversary does, so maliciously secure protocols for this setting allow the adversary to abort after seeing its own result.

<Quiz id="q5" />

## Garbled circuits, one AND gate at a time {#garbled}

Yao's protocol has two roles. Alice, the **garbler**, encrypts a Boolean circuit for $f$; Bob, the **evaluator**, runs the encrypted circuit on hidden values and learns only the output.

Alice gives every wire $w$ of the circuit two random labels, $k_w^0$ for the bit 0 and $k_w^1$ for the bit 1, each 16 bytes long. For an AND gate with input wires $a$, $b$ and output wire $c$, she writes four rows, one for each pair of input bits $(v_a, v_b)$:

$$
\mathrm{Enc}_{\,k_a^{v_a},\,k_b^{v_b}}\!\left(k_c^{\,v_a \wedge v_b}\right).
$$

Three rows encrypt $k_c^0$ and the row for $(1, 1)$ encrypts $k_c^1$. She shuffles the four rows and sends the table. Bob holds exactly one label for each input wire, so exactly one row decrypts, and he obtains one output label, which looks like 16 random bytes and does not tell him its bit.

![On the left, an AND gate with input wires a and b and output wire c; wire a carries the labels ka0 and ka1, wire b carries kb0 and kb1, and wire c carries kc0 and kc1. Below, a four-row table before shuffling: row 00 encrypts kc0 under ka0 and kb0, row 01 encrypts kc0 under ka0 and kb1, row 10 encrypts kc0 under ka1 and kb0, and row 11 encrypts kc1 under ka1 and kb1. An arrow labelled shuffle points to a second column headed sent to Bob, in random order, the bit pairs are not sent, which holds four numbered ciphertext boxes with no bit pairs.](figures/garbled-and.svg)

*Figure 4. A garbled AND gate. Each row is locked by one pair of input labels; after shuffling, the bit pairs are dropped and the row order says nothing about the bits.*

Two details are essential. The labels must look random: if a label were the bit itself, the table would hide nothing. The rows must be shuffled, or a technique called point-and-permute used instead, because a fixed order would tell Bob which input pair opened. In the program, the "encryption" is a one-time pad derived from SHA-256 of the two input labels, and 16 zero bytes after the output label let Bob recognise the row that opened correctly.

```python title="garble.py"
# One garbled AND gate: four shuffled rows, and the evaluator opens exactly one.
# For learning only; real garbling uses AES-based hashing and a vetted library.
import hashlib
import random

rng = random.Random(7)                           # seeded so the output repeats
lab = {w: [rng.randbytes(16), rng.randbytes(16)] for w in "abc"}
ZERO = bytes(16)                                 # tag that marks the right row


def pad(ka, kb):                                 # 32 bytes of key stream per row
    return hashlib.sha256(ka + kb).digest()


def xor(x, y):
    return bytes(i ^ j for i, j in zip(x, y))


table = [xor(pad(lab["a"][u], lab["b"][v]), lab["c"][u & v] + ZERO)
         for u in (0, 1) for v in (0, 1)]
rng.shuffle(table)
for u in (0, 1):
    for v in (0, 1):
        opened = [xor(pad(lab["a"][u], lab["b"][v]), row) for row in table]
        good = [o[:16] for o in opened if o[16:] == ZERO]
        print(f"a={u} b={v}: rows that open {len(good)}, output label k_c^{lab['c'].index(good[0])}")
```

```text id="garble-out"
a=0 b=0: rows that open 1, output label k_c^0
a=0 b=1: rows that open 1, output label k_c^0
a=1 b=0: rows that open 1, output label k_c^0
a=1 b=1: rows that open 1, output label k_c^1
```

A wrong row opens only if 16 bytes of hash output happen to be zero, which has probability $2^{-128}$. The printout names which label Bob obtained only because the program knows both labels; Bob himself sees 16 bytes.

**The millionaires, garbled.** Let Alice have $x_1 = 7$ and Bob $x_2 = 5$, in millions. Alice garbles a circuit that compares two 32-bit numbers and sends it with the 32 labels that encode her own bits. Bob needs the labels for his 32 bits, and he must get them without telling Alice the bits and without learning the other labels. Oblivious transfer, below, does exactly that. Bob then opens one row of every AND gate and XOR gate in turn and reaches one output label; Alice says which output label means 1. Both learn $f(7, 5) = 1$, that Alice is richer, and nothing more.

## Oblivious transfer and secret-shared circuits {#ot}

> [!DEFINITION] Oblivious transfer, 1-out-of-2 form
> A sender holds two messages $m_0, m_1$ and a receiver holds a bit $b$. At the end the receiver knows $m_b$ and nothing about $m_{1-b}$, and the sender knows nothing about $b$.

In Yao's protocol Alice is the sender with $(k_w^0, k_w^1)$ for each of Bob's input wires, and Bob's bit selects his label. Michael Rabin introduced oblivious transfer in 1981 in a different form, where one message arrives with probability one half and the sender does not learn whether it did. The 1-out-of-2 form is due to Even, Goldreich and Lempel (1985), and the two notions are equivalent up to reductions. Kilian proved in 1988 that OT is **complete**: any secure computation can be built from OT alone.

Practical OT uses public-key operations, for instance Diffie-Hellman, which makes each one expensive. **OT extension** (Ishai, Kilian, Nissim and Petrank, 2003) turns about 128 base OTs into millions of OTs with only symmetric cryptography. The [next chapter](/oblivious-transfer) builds both.

Garbling is one route to MPC; secret sharing is the other.

- **GMW** gives every party an additive share, over bits an XOR share, of every wire value. Because sharing is linear, XOR gates are computed locally and cost nothing; each AND gate needs interaction, through OT or through precomputed **Beaver triples** (Beaver, 1991).
- **BGW** (Ben-Or, Goldwasser and Wigderson, 1988) works with Shamir shares, tolerates $t < n/2$ semi-honest corrupted parties (it needs $t < n/3$ against malicious ones) and is information-theoretically secure. Additions are local, and each multiplication needs one round of communication to bring the polynomial degree back down.

The two routes trade rounds against bandwidth. A garbled circuit is sent once, so Yao's protocol needs a constant number of rounds but moves ciphertexts for every AND gate. Secret-sharing protocols send little per AND gate but need a round for every layer of AND gates, so their round count grows with the circuit's **multiplicative depth**, the longest chain of AND gates from input to output.

<Quiz id="q6" />

## MPC in deployment {#practice}

MPC was long considered a theoretical curiosity. The first realistic implementations appeared around 2004, and in 2012 the SPDZ protocol made malicious security with a dishonest majority efficient in concrete terms. Later chapters cover the applications in detail; four kinds stand out.

**A sealed-bid auction.** In January 2008 Danish sugar beet farmers traded production contracts in a double auction computed by MPC, the first large-scale practical deployment. Three servers ran the computation, one each for the buyer Danisco, the farmers' association DKS and the SIMAP research team, and found the market clearing price without any of them seeing a bid. About 1200 farmers took part (1229 according to the published report), and the protocol was secure against semi-honest servers.

**Private aggregate statistics.** In the Prio design, each client splits its report into additive shares and sends one share to each of several servers that are trusted not to collude. The servers add the shares they receive and combine the totals, so only the aggregate is revealed. Two additions make this work in practice. Clients attach validity proofs, so that one client cannot poison the sum with an out-of-range value, and calibrated statistical noise, **differential privacy**, is added so that the released aggregate says little about any single person. Systems of this kind measured the COVID-19 exposure-notification apps and ran telemetry experiments in Firefox, and the IETF is standardising successors to it as Internet-Drafts.

**Threshold key management.** Custody services and certificate authorities keep signing keys as shares and sign by MPC, as described in the [section on verifiable sharing](#vss).

**Private set intersection (PSI).** Two parties with sets $X$ and $Y$ learn $X \cap Y$ and nothing else. Uses include contact discovery and measuring how many people who saw an advertisement later bought the product.

| Framework | Parties | Adversary | Technique | Year |
|---|---|---|---|---|
| ABY | 2 | semi-honest | garbled circuits and secret sharing | 2015 |
| SPDZ | $n$ | malicious | secret sharing with MACs | 2012 |
| EMP-toolkit | 2 | both | garbled circuits with OT extension | 2016 |
| MP-SPDZ | $n$ | both | many protocols | 2020 |

## What garbling AES costs {#aes-cost}

AES-128 is the standard benchmark for two-party computation. The first secure computation of AES, reported in 2009, took several seconds per block against semi-honest adversaries. Three optimisations account for most of the progress since:

- **Free XOR** (Kolesnikov and Schneider, 2008) chooses all label pairs with one fixed secret difference, so XOR gates need no table at all.
- **Half-gates** (Zahur, Rosulek and Evans, 2015) garble an AND gate with 2 ciphertexts instead of 4.
- **OT extension** (2003) makes the evaluator's input labels cheap.

A widely used Boolean circuit for AES-128 has 6800 AND gates, 25,124 XOR gates and 1692 inverters; inverters are free as well, since they amount to an XOR with the constant 1. With 16-byte ciphertexts, the garbled circuit sizes are:

| Garbling | Ciphertexts | Size in bytes |
|---|---|---|
| textbook, 4 rows on every AND and XOR gate | 127,696 | 2,043,136 |
| free XOR, 4 rows per AND gate | 27,200 | 435,200 |
| free XOR with row reduction, 3 per AND gate | 20,400 | 326,400 |
| half-gates, 2 per AND gate | 13,600 | 217,600 |

The half-gates circuit, with 2 ciphertexts per AND gate, is 217,600 bytes, about 212.5 KiB. Bob also needs 128 OTs for his half of the input. The garbling and evaluation work is small on a modern processor, so the network decides. At 1 Gbit/s, sending 217,600 bytes takes $217{,}600 \times 8 / 10^9$ seconds, about 1.74 ms, so on a fast local network a garbled AES block takes about 2 ms in all, unless the link is faster.

On a wide-area network with a 30 ms round trip, round count matters more than size. Yao's protocol finishes in about one round trip, roughly 30 ms. A GMW-style protocol needs a round for each layer of AND gates, and AES has an AND depth of about 40 (the exact figure depends on the circuit), so it takes about $40 \times 30$ ms $= 1.2$ s. The right protocol family therefore depends on the network, and real deployments measure both latency and bandwidth before choosing.

<details><summary>Full program</summary>

```python title="cost.py"
# Size and transfer time of a garbled AES-128 circuit (6800 AND, 25124 XOR gates).
AND, XOR, CT = 6800, 25124, 16                   # gate counts, bytes per ciphertext
GBPS, RTT, DEPTH = 1e9, 0.030, 40                # 1 Gbit/s link, 30 ms WAN, AND depth
plans = [("textbook, 4 rows on every gate", 4 * (AND + XOR)),
         ("free XOR, 4 rows per AND", 4 * AND),
         ("free XOR, 3 rows per AND", 3 * AND),
         ("half-gates, 2 rows per AND", 2 * AND)]
for name, rows in plans:
    size = rows * CT
    print(f"{name:31} {size:>9,} bytes {size / 1024:7.1f} KiB "
          f"{size * 8 / GBPS * 1e3:6.2f} ms")
print(f"WAN: Yao about {RTT * 1e3:.0f} ms, GMW about {DEPTH} x {RTT * 1e3:.0f} ms"
      f" = {DEPTH * RTT:.1f} s")
```

```text id="cost-out"
textbook, 4 rows on every gate  2,043,136 bytes  1995.2 KiB  16.35 ms
free XOR, 4 rows per AND          435,200 bytes   425.0 KiB   3.48 ms
free XOR, 3 rows per AND          326,400 bytes   318.8 KiB   2.61 ms
half-gates, 2 rows per AND        217,600 bytes   212.5 KiB   1.74 ms
WAN: Yao about 30 ms, GMW about 40 x 30 ms = 1.2 s
```

</details>

Fully homomorphic encryption (FHE), first constructed by Craig Gentry in 2009, offers a different trade. A client encrypts its data, a server computes on the ciphertexts without any interaction, and only the client can decrypt the result. Libraries such as SEAL, OpenFHE and TFHE can even evaluate neural networks this way, at a cost of many orders of magnitude over computing in the clear. FHE suits a single data owner outsourcing to a cloud; MPC suits several owners who each keep their data. The two are complementary, and some systems use both.

<Quiz id="q7" />

<Quiz id="q8" />

## A last exercise: one share that lies {#exercise}

The three holders of the $(2, 3)$ sharing over $\mathbb{F}_{17}$ meet to rebuild the secret. Holders 1 and 2 present their true shares $(1, 1)$ and $(2, 8)$, but holder 3 presents $(3, 4)$ instead of $(3, 15)$. Compute the secret that each pair would rebuild. Can the group tell who lied? How many holders would it take to identify one liar?

> [!SOLUTION] Show solution
> 1. Pair $\{1, 2\}$: the line through $(1, 1)$ and $(2, 8)$ has slope 7 and intercept $1 - 7 = -6 \equiv 11$.
> 2. Pair $\{1, 3\}$: the slope is $(4 - 1) \cdot 2^{-1} = 3 \cdot 9 = 27 \equiv 10$, and the intercept is $1 - 10 = -9 \equiv 8$.
> 3. Pair $\{2, 3\}$: the slope is $4 - 8 = -4 \equiv 13$, and the intercept is $8 - 2 \cdot 13 = -18 \equiv 16$.
> 4. The three pairs give 11, 8 and 16. The group sees that something is wrong, because an honest sharing gives the same value for every pair, but each of the three pairs could be the honest one, so the liar cannot be named.
> 5. With four holders and one liar, the three honest shares lie on one line and the false one does not, so the line, and the liar, are found. In general, shares on a polynomial of degree at most $t - 1$ form a Reed-Solomon codeword, and $t + 2e$ shares suffice to correct $e$ false ones; here $t = 2$ and $e = 1$ give 4.
