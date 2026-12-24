---
title: "How to Read a PQC Paper: Anatomy, Notation and Security Games"
slug: "reading-a-pqc-paper-notation-and-games"
date: "2026-12-24"
updated: "2026-12-24"
description: "How a post-quantum cryptography paper is organised and in which order to read it, the notation it uses, the games that define IND-CPA, IND-CCA and EUF-CMA security, what a reduction promises and what a loose one costs, and a complete game-hopping proof for a module-LWE encryption scheme."
tags: [quantum-computing, post-quantum-cryptography, research-papers, notation, security-games, ind-cpa, ind-cca, euf-cma, reductions, tightness, game-hopping, module-lwe]
series: "quantum-computing"
series_order: 39
teaches: [qc-paper-anatomy, qc-three-pass-reading, qc-crypto-notation, qc-negligible-versus-small, qc-security-game-template, qc-kem-ind-cca-game, qc-euf-and-suf-cma, qc-advantage-conventions, qc-concrete-versus-asymptotic, qc-reduction-direction, qc-reduction-loss, qc-mlwe-ind-cpa-game-hopping]
mentions: [qc-module-lwe, qc-ml-kem, qc-ml-dsa, qc-slh-dsa, qc-k-pke, qc-core-svp, qc-fujisaki-okamoto-transform, qc-regev-ind-cpa-proof, crypto-security-game, crypto-ind-cpa, crypto-ind-cca, crypto-euf-cma, crypto-game-hopping, crypto-tight-reductions]
prerequisites: [code-based-crypto-and-isogenies, ml-kem-fo-transform-and-hybrids, from-regev-to-ml-kem, learning-with-errors, ml-dsa-and-falcon]
merged_from: []
---

The lattice, hash and code chapters of this series quoted results from research papers: a reduction from module-LWE, a bound on decryption failures, a security level taken from a table. This chapter and the next one show you how to read those papers yourself. This one covers what every paper shares: how it is laid out and in which order to read it, the notation, the games that define security, the reductions that prove it, and one complete proof taken apart hop by hop. The next chapter adds random oracles, parameter tables and a full theorem read phrase by phrase.

The cryptography series introduces [security games](/security-games), the [notions of indistinguishability and unforgeability](/indistinguishability-and-unforgeability) (IND-CPA, IND-CCA, EUF-CMA) and [reduction proofs](/reduction-proofs) for classical schemes. Here each idea gets a short recap, and then we read it the way a post-quantum paper writes it.

## How a paper is laid out {#anatomy}

A paper that proposes or analyses a scheme is long and dense, and most readers give up in the preliminaries. The remedy is to know the layout in advance and to read the parts in the order that answers your questions fastest. Almost every such paper has the same seven parts:

1. **Abstract.** The result in a paragraph.
2. **Introduction.** The problem, the contribution and how it compares with earlier work.
3. **Preliminaries.** Notation, definitions and the hardness assumptions.
4. **Construction.** The algorithms of the scheme.
5. **Security.** The theorems and their proofs.
6. **Parameters.** Concrete sizes, security estimates and often benchmarks.
7. **Conclusion and appendices.** Open questions, and the long proofs that did not fit in the body.

The centre of the paper is its main theorem, and nearly every security theorem has the same shape.

> [!DEFINITION] The shape of a security theorem
> Scheme $Y$ is secure in the sense of a game $G$, in a model $Z$, provided that problem $X$ is hard.

For ML-KEM, $X$ is module-LWE, $Y$ is the KEM, $G$ is the IND-CCA game, and $Z$ is the random oracle model or its quantum version. It helps to treat the theorem as a contract between the authors and the reader. Everything before it motivates the contract and defines its terms. Everything after it is evidence that the contract holds, together with what it costs to meet.

Experienced readers do not read a paper from the first page to the last. They make up to three passes, and each pass asks a different question.

- **Pass 1, about 15 minutes: what is claimed?** Read the abstract, the introduction, the statements of the theorems (skip the proofs) and the tables. Look for the main theorem first and the parameter table second. At the end you should be able to say in one sentence which problem the paper addresses, what it proves or builds, and which assumption it rests on.
- **Pass 2, one to two hours: what is built?** Make this pass only if the theorem and the table both survive the first one, meaning the result matters to you and the numbers look plausible. Read the definitions, the construction and the parameter table carefully, until you could sketch the algorithms on paper.
- **Pass 3, several days: why is it true?** Re-derive the proof yourself, one step at a time, and fill in every step the authors skipped.

![Seven stacked boxes name the parts of a paper from top to bottom: abstract, introduction, preliminaries, construction, security (theorem and proof), parameters, and conclusion with appendices. Three columns of dots on the right show which passes visit each part. Pass 1 visits the abstract, the introduction, the security part and the parameters. Pass 2 visits the preliminaries, the construction and the parameters. Pass 3 visits the security part and the appendices. A legend gives the time for each pass: about 15 minutes, one to two hours, several days.](figures/paper-passes.svg)

*Figure 1. Which parts of a paper each pass reads. The security part is visited twice: its theorem statement in the first pass, its proof in the third.*

Some papers have no theorem at all, and that is normal for their kind. An attack paper states a running time: an algorithm that recovers keys at some cost, usually with an implementation. An implementation paper states a benchmark table with cycle counts on a named processor, or the number of power traces an attack needs. A survey maps the literature. For each kind, the first pass looks for that contract: the running time, the benchmark or the map.

<Quiz id="q1" />

## A dictionary of notation {#notation}

Notation is the first obstacle in any paper, and the symbols are mostly shared across the field. It helps to say each symbol aloud as you read it, so that a formula becomes a sentence. The table gives the usual reading of the symbols you will meet in post-quantum papers.

| Symbol | Read aloud | Meaning |
|---|---|---|
| $\lambda$ | lambda | the security parameter |
| $1^\lambda$ | one to the lambda | $\lambda$ written in unary, as a string of $\lambda$ ones |
| $x \xleftarrow{\text{\textdollar}} S$ | x sampled from S | a uniform choice from a finite set $S$ |
| $x \gets D$ | x drawn from D | a sample from the distribution $D$, or an assignment |
| $y \gets \mathcal{A}(x)$ | y from A of x | run the algorithm $\mathcal{A}$, which may flip coins |
| $\mathcal{A}^{\mathcal{O}}$ | A with oracle O | $\mathcal{A}$ may query $\mathcal{O}$ and sees only its answers |
| $\Pr[E : \text{steps}]$ | probability of E after the steps | the steps are run, then $E$ is checked |
| PPT | probabilistic polynomial time | efficient |
| $\mathrm{negl}(\lambda)$ | negligible in lambda | smaller than every inverse polynomial |
| $\bot$ | bottom | failure or rejection |
| $a \,\|\, b$ | a concatenated with b | the string $a$ followed by $b$ |
| $\mathrm{Adv}^{\mathrm{game}}_{\mathrm{scheme}}(\mathcal{A})$ | advantage of A | how much better than guessing $\mathcal{A}$ does |
| $G_i$ | game i | one step in a chain of games |
| $H$, $G$, RO | random oracle | a hash function treated as ideal |
| $H : \{0,1\}^* \to \{0,1\}^n$ | H from strings to n bits | inputs of any length, outputs of $n$ bits |
| KeyGen, Encaps, Decaps | a KEM | its three algorithms |
| $\delta$ | delta | correctness error: an honest ciphertext fails to decrypt |
| $q_H$, $q_D$ | q H, q D | the numbers of hash and decryption queries |
| $\chi$, $\beta_\eta$, $D_\sigma$ | chi, beta eta, D sigma | generic noise, centred binomial, discrete Gaussian |
| $R_q$, $R_q^k$, $R_q^{m \times k}$ | R q, R q to the k | the ring $\mathbb{Z}_q[x]/(x^n + 1)$, vectors and matrices over it |
| $\mathrm{poly}$, $O(\cdot)$, $\tilde{O}(\cdot)$ | poly, big O, soft O | polynomial; growth rate; growth rate up to log factors |
| $\lceil x \rfloor$ | round x | the integer nearest to $x$ |

A few entries need more than a line. The **security parameter** $\lambda$ sets the size of everything. A scheme with 128-bit security has $\lambda = 128$: its keys and the running time of its honest algorithms grow polynomially in $\lambda$, while the best attack should cost about $2^{\lambda}$ operations. The unary input $1^\lambda$ is a historical convention. Complexity theory measures running time against the length of the input, and handing KeyGen a string of $\lambda$ ones makes "polynomial in the input length" mean "polynomial in $\lambda$". The odd notation carries no deeper meaning than that.

In $x \xleftarrow{\text{\textdollar}} S$ the dollar sign over the arrow means a uniform random choice, and papers often write $x \gets D$ for a draw from any other distribution. When the right-hand side is an ordinary value, the same arrow is a plain assignment. The arrow in $y \gets \mathcal{A}(x)$ reminds you that $\mathcal{A}$ may use random coins, so $y$ is a random variable. **Oracle access** $\mathcal{A}^{\mathcal{O}}$ means that $\mathcal{A}$ may send inputs to $\mathcal{O}$ and receive outputs, and learns nothing else about how $\mathcal{O}$ computes them. Papers do not agree on the order inside $\Pr[\cdot]$: some write the event first and the experiment after the colon, as in the table, and others list the experiment first.

The noise symbols are the ones from the [learning-with-errors chapter](/learning-with-errors): $\chi$ is a generic noise distribution, $\beta_\eta$ is the [centred binomial distribution](/from-regev-to-ml-kem#cbd) with parameter $\eta$ that ML-KEM uses, and $D_\sigma$ is the discrete Gaussian of width $\sigma$ that Falcon uses.

### Negligible describes how a function shrinks {#negligible}

The most misread entry in the table is "negligible". Many readers take it to mean "very small", but the word describes how a function behaves as $\lambda$ grows.

> [!DEFINITION] Negligible function
> We call $f$ negligible when, for each polynomial $p$, there is a $\lambda_0$ such that $f(\lambda) < 1/p(\lambda)$ for every $\lambda > \lambda_0$.

The function $2^{-\lambda}$ is negligible, because an exponential eventually beats every polynomial. The function $1/\lambda^{1000}$ is not: take $p(\lambda) = \lambda^{1001}$, and then $f(\lambda) = \lambda / p(\lambda)$ exceeds $1/p(\lambda)$ for every $\lambda > 1$. Yet at the size that matters in practice, $1/\lambda^{1000}$ is by far the smaller number. At $\lambda = 128 = 2^7$ it equals $2^{-7000}$, while $2^{-\lambda}$ is only $2^{-128}$. The program compares the two through their base-2 logarithms, since the numbers themselves are too small for a floating-point variable.

```python title="negl.py"
# Negligible versus small: compare 2^-lam with lam^-1000.
# The numbers underflow a float, so we compare their base-2 logarithms.
from math import log2


def log_exp(lam):                  # log2 of 2^-lam
    return -lam


def log_poly(lam):                 # log2 of lam^-1000
    return -1000 * log2(lam)


for lam in (128, 1024, 10_000, 20_000):
    a, p = log_exp(lam), log_poly(lam)
    smaller = "2^-lam" if a < p else "lam^-1000"
    print(f"lam = {lam:>6}: 2^-lam = 2^{a:.0f}, lam^-1000 = 2^{p:.0f}, smaller: {smaller}")

# the last lam at which lam^-1000 is still the smaller one
last = max(lam for lam in range(2, 100_000) if log_poly(lam) <= log_exp(lam))
print("2^-lam is smaller for every lam from", last + 1, "on")
```

```text id="negl-out" output-of="negl"
lam =    128: 2^-lam = 2^-128, lam^-1000 = 2^-7000, smaller: lam^-1000
lam =   1024: 2^-lam = 2^-1024, lam^-1000 = 2^-10000, smaller: lam^-1000
lam =  10000: 2^-lam = 2^-10000, lam^-1000 = 2^-13288, smaller: lam^-1000
lam =  20000: 2^-lam = 2^-20000, lam^-1000 = 2^-14288, smaller: 2^-lam
2^-lam is smaller for every lam from 13747 on
```

The negligible function overtakes the polynomial one only once $\lambda$ reaches 13747, a security parameter nobody will ever use. Asymptotic papers use "negligible" so that they need not track constants, and the word says nothing about any particular value of $\lambda$. Concrete papers and standards replace it with an explicit bound, such as $2^{-128} + q_H \delta$ for a KEM: a guessing term plus one chance of hitting a decryption failure per hash query. When you read a proof, translate each $\mathrm{negl}(\lambda)$ into the concrete term behind it, because that term decides the parameters.

<Quiz id="q2" />

## Security is a game {#games}

A security definition in a paper is a game played between two algorithms, and once you know the template every new definition reads quickly. The template has four parts.

- The **challenger** is honest and holds the secrets: the secret key and any hidden bits.
- The **adversary** $\mathcal{A}$ is an arbitrary efficient algorithm. The definition assumes nothing about its strategy.
- The **oracles** are services the challenger offers, such as decrypting or signing. The adversary sees their answers and nothing of their workings.
- The **win condition** decides the outcome. The game outputs 1 when the adversary wins.

The adversary's **advantage** measures how much better it does than the trivial strategy. A scheme is secure when every efficient adversary's advantage is small.

### IND-CPA: an eavesdropper who holds the public key {#ind-cpa}

The IND-CPA game for public-key encryption (PKE) asks whether a ciphertext reveals anything about which of two messages it encrypts.

1. The challenger runs $(pk, sk) \gets \mathrm{KeyGen}(1^\lambda)$ and gives $pk$ to $\mathcal{A}$.
2. $\mathcal{A}$ chooses two messages $m_0$ and $m_1$ of the same length, $|m_0| = |m_1|$.
3. The challenger picks $b \xleftarrow{\text{\textdollar}} \{0,1\}$ and sends $ct^* \gets \mathrm{Enc}(pk, m_b)$.
4. $\mathcal{A}$ outputs a guess $b'$ and wins if $b' = b$.

![Two tall boxes, the challenger on the left and the adversary on the right. The challenger generates a key pair and a random bit b. Four arrows cross the gap from top to bottom: pk goes to the adversary; the two messages m0 and m1 come back; the challenge ciphertext ct* goes to the adversary, computed as the encryption of m_b; the guess b' comes back. The adversary picks the two messages with equal length and outputs the guess; the challenger declares a win if b' equals b.](figures/ind-cpa.svg)

*Figure 2. The IND-CPA game. Every arrow is a message between the two algorithms; nothing else passes between them.*

$$
\mathrm{Adv}^{\mathrm{IND\text{-}CPA}}_{\mathrm{PKE}}(\mathcal{A}) = \Bigl|\Pr[b' = b] - \tfrac{1}{2}\Bigr|
$$

The $\tfrac{1}{2}$ is the success rate of a coin flip, which every adversary can achieve without looking at $ct^*$. An advantage of 0 means the ciphertext tells the adversary nothing it can use. An advantage of $\tfrac{1}{2}$ means it always wins; an adversary that always loses also has advantage $\tfrac{1}{2}$, because flipping its answer makes it always win.

Two details of the game are easy to pass over. There is no encryption oracle, because with the public key the adversary can encrypt anything it likes by itself, so the "chosen-plaintext" power comes for free. That power alone defeats any deterministic public-key scheme: the adversary encrypts $m_1$ itself and compares the result with $ct^*$. The messages must also have equal length, because encryption does not hide length. If $m_0$ were one byte and $m_1$ a megabyte, the adversary would read the answer off the size of $ct^*$. A scheme that wanted to hide lengths would have to pad every message to a fixed maximum.

Papers also disagree on how to write the advantage. Some use the two-sided form $\bigl|\Pr[b' = 1 \mid b = 1] - \Pr[b' = 1 \mid b = 0]\bigr|$. Write $P_1$ and $P_0$ for the two conditional probabilities. Since $b$ is uniform,

$$
\begin{aligned}
\Pr[b' = b] &= \tfrac{1}{2} P_1 + \tfrac{1}{2}(1 - P_0),\\
\Pr[b' = b] - \tfrac{1}{2} &= \tfrac{1}{2}(P_1 - P_0),
\end{aligned}
$$

so the two-sided advantage is exactly twice the standard one. Check which form a paper uses before you compare its bound with another paper's.

The program plays the game exactly against four toy schemes. Like every program in this series, it is written for learning only; real systems use a vetted library. A scheme here is a function of the message and a coin, and the program runs every value of $b$ and every coin, so the probabilities are exact fractions.

```python title="ind_cpa.py"
# The IND-CPA game, played exactly: every hidden bit b and every coin of the scheme.
# Toy schemes for learning only; real systems use a vetted library.
from fractions import Fraction

COINS = range(4)                                     # the scheme's coins, equally likely


def enc_ideal(m, c): return (len(m), c)              # hides all but the length
def enc_det(m, c):   return (len(m), sum(m) % 251)   # uses no coins at all
def enc_leaky(m, c): return (len(m), c, m[0] & 1 if c == 0 else c & 1)


def play(enc, m0, m1, guess):                        # returns Pr[b' = b] and Pr[b' = 1 | b]
    out = {b: [guess(enc([m0, m1][b], c), enc) for c in COINS] for b in (0, 1)}
    p1 = {b: Fraction(sum(out[b]), len(COINS)) for b in (0, 1)}
    return (p1[1] + 1 - p1[0]) / 2, p1


tests = [("deterministic", enc_det, b"\x00", b"\x01", lambda ct, e: int(ct == e(b"\x01", 0))),
         ("leaks 1 bit 1/4 of the time", enc_leaky, b"\x00", b"\x01", lambda ct, e: ct[2]),
         ("ideal, equal lengths", enc_ideal, b"\x00", b"\x01", lambda ct, e: int(ct[0] == 2)),
         ("ideal, 1 byte vs 1 MB", enc_ideal, b"\x00", bytes(10**6), lambda ct, e: int(ct[0] > 1))]
for name, enc, m0, m1, guess in tests:
    win, p1 = play(enc, m0, m1, guess)
    print(f"{name:28} Pr[b'=b] = {str(win):4} Adv = {str(abs(win - Fraction(1, 2))):4}"
          f" two-sided = {abs(p1[1] - p1[0])}")
```

```text id="ind-cpa-out" output-of="ind_cpa"
deterministic                Pr[b'=b] = 1    Adv = 1/2  two-sided = 1
leaks 1 bit 1/4 of the time  Pr[b'=b] = 5/8  Adv = 1/8  two-sided = 1/4
ideal, equal lengths         Pr[b'=b] = 1/2  Adv = 0    two-sided = 0
ideal, 1 byte vs 1 MB        Pr[b'=b] = 1    Adv = 1/2  two-sided = 1
```

The deterministic scheme loses completely to the re-encryption trick. The leaky scheme reveals the low bit of the message when its coin is 0, so the adversary is right on that quarter of the coins and right half the time on the rest: $\tfrac{1}{4} + \tfrac{3}{4} \cdot \tfrac{1}{2} = \tfrac{5}{8}$, an advantage of $\tfrac{1}{8}$, and a two-sided advantage of $\tfrac{1}{4}$. The ideal scheme gives nothing away while the lengths are equal, and everything once they differ.

<Quiz id="q3" />

### IND-CCA, and the version for KEMs {#ind-cca}

The IND-CCA game adds a **decryption oracle**. The adversary may ask for the decryption of any ciphertext it likes, except the challenge $ct^*$ itself, since decrypting that would win the game trivially. In the older CCA1 variant the oracle is available only before the challenge; in CCA2 it stays available afterwards. When a modern paper writes "CCA" it means CCA2. The oracle models real situations: a padding oracle, a server whose error messages depend on the plaintext, and the [reaction attack on the raw Kyber encryption scheme](/ml-kem-fo-transform-and-hybrids#attack), which recovers the secret key from decryption results alone.

A KEM has no messages for the adversary to choose, so its game is stated as **real or random**. The challenger encapsulates a key and then shows the adversary either that key or a fresh random one. Papers typeset a game as a numbered box of pseudocode, with each oracle in a box beside it:

$$
\begin{aligned}
&\underline{\text{Game IND-CCA}^{\mathcal{A}}_{\mathrm{KEM}}}\\
&1.\ (pk, sk) \gets \mathrm{KeyGen}(1^\lambda)\\
&2.\ (ct^*, K_0) \gets \mathrm{Encaps}(pk)\\
&3.\ K_1 \xleftarrow{\text{\textdollar}} \{0,1\}^{256}\\
&4.\ b \xleftarrow{\text{\textdollar}} \{0,1\}\\
&5.\ b' \gets \mathcal{A}^{\mathrm{DEC}}(pk, ct^*, K_b)\\
&6.\ \text{return } [\, b' = b \,]
\end{aligned}
$$

$$
\begin{aligned}
&\underline{\text{Oracle } \mathrm{DEC}(ct)}\\
&\text{if } ct = ct^*\text{: return } \bot\\
&\text{return } \mathrm{Decaps}(sk, ct)
\end{aligned}
$$

The game outputs 1 when $b' = b$, and papers write that event as $\mathrm{Game}^{\mathcal{A}} \Rightarrow 1$. The advantage line then reads $\bigl|\Pr[\mathrm{Game}^{\mathcal{A}} \Rightarrow 1] - \tfrac{1}{2}\bigr|$, which is the same $\bigl|\Pr[b' = b] - \tfrac{1}{2}\bigr|$ as before.

The real-or-random form fits how KEMs are used. The key $K$ goes on to a symmetric cipher, and the cipher's own proof assumes a uniformly random key. The KEM must therefore deliver a key that looks as good as a fresh random one, even to an adversary who has seen $ct^*$ and can query decapsulation. FIPS 203 states the security of ML-KEM as IND-CCA in exactly this sense, with 256-bit shared keys.

<Quiz id="q4" />

### EUF-CMA and SUF-CMA: forging signatures {#euf-cma}

For signatures the adversary's goal is to create a valid signature it was never given. The EUF-CMA game, short for existential unforgeability under chosen-message attack, starts by handing $\mathcal{A}$ a fresh public key $pk$. The sign oracle signs any message $m$ the adversary asks for and records it, $Q \gets Q \cup \{m\}$. At the end $\mathcal{A}$ outputs a pair $(m^*, \sigma^*)$ and wins if

$$
\mathrm{Verify}(pk, m^*, \sigma^*) = 1 \ \text{and}\ m^* \notin Q .
$$

The advantage is the winning probability itself, with no $\tfrac{1}{2}$ subtracted. An adversary that guesses a signature at random succeeds with probability about $2^{-\lambda}$, which is already negligible, so the trivial baseline is essentially zero. Subtracting $\tfrac{1}{2}$ here is a common slip when moving between encryption and signature papers.

"Existential" means the adversary chooses the message it forges, even a meaningless string. A universal forgery, on a message the challenger chooses, is a stronger attack, so ruling out existential forgeries rules out more. The **strong** version, SUF-CMA, records pairs: $Q$ collects $(m, \sigma)$, and the adversary also wins with a new signature on a message it already had signed. That matters when signatures serve as identifiers, for example of transactions. FIPS 204 says ML-DSA is designed to be SUF-CMA secure, while for SLH-DSA, FIPS 205 gives the security categories in terms of EUF-CMA.

The program plays both games against a toy signature that carries one spare byte its verifier ignores. To keep the program short, a MAC (HMAC-SHA-256, checked against a published test vector) stands in for the signature; the game has the same shape.

```python title="suf_game.py"
# EUF-CMA and SUF-CMA against a toy signature with a loose byte. A MAC (HMAC-SHA-256)
# stands in for the signature to keep the program short; the games are the same.
import hashlib
import hmac

KAT = "b0344c61d8db38535ca8afceaf0bf12b881dc200c9833da726e9376c2e32cff7"  # RFC 4231, case 1
assert hmac.new(b"\x0b" * 20, b"Hi There", hashlib.sha256).hexdigest() == KAT

KEY = bytes(range(32))                                   # the challenger's secret


def tag(m):       return hmac.new(KEY, m, hashlib.sha256).digest()
def sign(m):      return tag(m) + b"\x00"                # 32-byte tag and a spare byte
def verify(m, s): return len(s) == 33 and hmac.compare_digest(s[:32], tag(m))


Q = set()                                                # what the sign oracle handed out
def sign_oracle(m):
    s = sign(m)
    Q.add((m, s))
    return s


m = b"pay Bob"                                           # the adversary asks once...
s = sign_oracle(m)
m_star, s_star = m, s[:32] + b"\x01"                     # ...and changes the spare byte
ok = verify(m_star, s_star)
print("forgery verifies:", ok)
print("EUF-CMA win (message never queried):", ok and m_star not in {x for x, _ in Q})
print("SUF-CMA win (pair never returned):  ", ok and (m_star, s_star) not in Q)
```

```text id="suf-out" output-of="suf_game"
forgery verifies: True
EUF-CMA win (message never queried): False
SUF-CMA win (pair never returned):   True
```

The forgery verifies, yet it does not count in the EUF-CMA game, because the adversary had a signature on that message already. Under SUF-CMA the same pair wins, and the scheme is broken in that stronger sense.

<Quiz id="q5" />

### Asymptotic and concrete statements {#concrete}

The same definition appears in two styles. The **asymptotic** style says that a scheme is secure if every PPT adversary has negligible advantage. The **concrete** style says that a scheme is $(t, q, \epsilon)$-secure if every adversary that runs in time at most $t$ and makes at most $q$ oracle queries has advantage at most $\epsilon$. The mathematics is the same. The concrete style keeps every constant in view, and parameters are chosen from it: a designer who targets 128 bits needs $\epsilon$ tiny for $t$ near $2^{128}$, and only a concrete bound says how tiny.

When you meet a game you have not seen before, three questions decode it: who holds the secret, which oracles the adversary may call (and which inputs they refuse), and what counts as a win.


## Every proof runs on a reduction {#reductions}

Nobody can prove that ML-KEM is unbreakable. Such a proof would settle questions in complexity theory that are far beyond current mathematics. Every security theorem is therefore relative: it shows that anyone able to break the scheme could also solve a problem that has resisted years of study and is believed to be hard.

The proof is a **reduction**. Suppose an adversary $\mathcal{A}$ breaks the scheme. From it we build an algorithm $\mathcal{B}$ that solves the problem, using $\mathcal{A}$ as a subroutine. For a lattice KEM, $\mathcal{B}$ receives a module-LWE instance $(A, t)$ and must decide whether $t = As + e$ or $t$ is uniform. It embeds $(A, t)$ in a public key, plays the challenger for $\mathcal{A}$ without knowing any secret, and turns $\mathcal{A}$'s guess into its own answer, "real" or "random".

![An outer box labelled B, a distinguisher for MLWE. An arrow from the left brings in (A, t) and an arrow to the right carries B's answer, 1 or 0. Inside B, a box for the simulated challenger sits above a box for the adversary A, which breaks the scheme with advantage epsilon. An arrow down from the challenger to A carries pk = (A, t) and the challenge ct*, and an arrow up carries A's guess b'.](figures/reduction.svg)

*Figure 3. A reduction. To $\mathcal{A}$ the simulated challenger looks like the real one, so $\mathcal{A}$'s success becomes $\mathcal{B}$'s.*

Read the direction carefully. The reduction says "if $\mathcal{A}$ exists, then $\mathcal{B}$ exists". Its contrapositive is the statement we want: if no efficient $\mathcal{B}$ exists, because module-LWE is hard, then no efficient $\mathcal{A}$ exists. The reduction does not attack module-LWE. A first-time reader sometimes concludes that a paper has broken lattices because it "builds an MLWE solver"; in fact the reduction stakes the scheme's security on the lattice problem.

The theorem itself is an inequality of a standard shape:

$$
\mathrm{Adv}^{\mathrm{scheme}}(\mathcal{A}) \le L \cdot \mathrm{Adv}^{\mathrm{problem}}(\mathcal{B}) + \epsilon_{\mathrm{stat}} ,
$$

where $\mathcal{B}$ runs in about the time of $\mathcal{A}$ plus the cost of the simulation. The **loss factor** $L \ge 1$ measures how much advantage is lost in the conversion, and $\epsilon_{\mathrm{stat}}$ collects statistical terms such as the correctness error or the chance of a lucky guess. A reduction is **tight** when $L = 1$ and $\epsilon_{\mathrm{stat}}$ is close to 0. It is **loose** when $L$ is large, for example the number of hash queries $q_H$.

### What a loose reduction costs {#tightness}

To see the cost, say that a problem has $s$ bits of security if every algorithm that runs in time $t$ has advantage at most $t / 2^{s}$. An attacker that spends $2^{s-40}$ steps on the problem therefore succeeds with probability at most $2^{-40}$. Now suppose the reduction loses $L = 2^{\ell}$. Then an adversary against the scheme that runs in time $t$ has

$$
\mathrm{Adv}^{\mathrm{scheme}} \le 2^{\ell} \cdot \frac{t}{2^{s}} = \frac{t}{2^{s - \ell}} ,
$$

so the theorem guarantees only $s - \ell$ bits for the scheme. For a 128-bit guarantee the problem must have $s \ge 128 + \ell$ bits.

| Loss $L$ | $\ell$ | Bits for 128 |
|---|---|---|
| $1$ (tight) | $0$ | $128$ |
| $q_H = 2^{64}$ | $64$ | $192$ |
| $q_H^2$ with $q_H = 2^{60}$ | $120$ | $248$ |

Each bit of loss costs one bit of problem hardness, and harder lattice problems mean larger dimensions, so larger keys and ciphertexts and slower operations. Designers usually respond by arguing that the loss comes from the proof technique and that no known attack exploits it. That argument is a judgement and carries no proof, and a careful paper says so in a sentence such as "the parameters are chosen according to the best known attacks rather than the reduction". The Kyber authors did exactly this: they set the parameters of what became ML-KEM by the core-SVP cost of attacking the module-LWE instance, and they did not size them by the quantum random-oracle bound. Two opposite mistakes are common when reading such papers: taking a loose bound literally, and ignoring it without saying so.

<Quiz id="q6" />

## A complete game-hopping proof {#game-hopping}

Papers usually compress a security proof into a few lines. Seeing one proof with every step written out is the best preparation for reading the compressed versions. The scheme is the module-LWE encryption scheme of Lindner and Peikert's style, which is [K-PKE](/from-regev-to-ml-kem#k-pke) without the compression step. Its noise comes from $\beta_\eta$, and its ring is $R_q$ with module rank $k$.

- **KeyGen.** Choose $A \xleftarrow{\text{\textdollar}} R_q^{k \times k}$ and $s, e \gets \beta_\eta^k$. Set $t = As + e$, publish $pk = (A, t)$ and keep $sk = s$.
- **Enc**$(pk, m)$. Choose $r, e_1 \gets \beta_\eta^k$ and $e_2 \gets \beta_\eta$. Output $(u, v)$ with $u = A^{T} r + e_1$ and $v = t^{T} r + e_2 + \lceil q/2 \rfloor m$. Here $\lceil q/2 \rfloor$ is $q/2$ rounded to the nearest integer, and the message $m$ is a polynomial in $R_q$ whose coefficients are bits, so each message bit is encoded as 0 or about $q/2$.

The assumption is decision module-LWE. A distinguisher $\mathcal{B}$ sees a matrix $A \xleftarrow{\text{\textdollar}} R_q^{m \times k}$ with $m$ rows (equations) and $k$ columns (unknowns), together with either $t = As + e$ for $s, e$ drawn from $\beta_\eta$, or a uniform $t \xleftarrow{\text{\textdollar}} R_q^{m}$:

$$
\begin{aligned}
\mathrm{Adv}^{\mathrm{MLWE}}_{m,k,\eta}(\mathcal{B}) = \bigl|\,&\Pr[\mathcal{B}(A, As + e) = 1]\\
-\ &\Pr[\mathcal{B}(A, t) = 1]\,\bigr| .
\end{aligned}
$$

The letter $m$ here counts rows. Papers often reuse a letter in this way, and the subscript position tells you which meaning is intended.

> [!THEOREM] IND-CPA security from module-LWE
> For every adversary $\mathcal{A}$ there are distinguishers $\mathcal{B}_1$ and $\mathcal{B}_2$, whose running times are close to that of $\mathcal{A}$, with
> $$
> \begin{aligned}
> \mathrm{Adv}^{\mathrm{IND\text{-}CPA}}(\mathcal{A}) \le\ &\mathrm{Adv}^{\mathrm{MLWE}}_{k,k,\eta}(\mathcal{B}_1)\\
> +\ &\mathrm{Adv}^{\mathrm{MLWE}}_{k+1,k,\eta}(\mathcal{B}_2) .
> \end{aligned}
> $$

The proof walks through three games. Write $S_i$ for the event $b' = b$ in game $G_i$.

- $G_0$ is the real IND-CPA game.
- $G_1$ is the same, except that $t$ in the public key is uniform.
- $G_2$ is the same as $G_1$, except that the challenge is $(u, v' + \lceil q/2 \rfloor m_b)$ with $(u, v')$ uniform.

![Three boxes stacked vertically with arrows between them. The top box is game G0, the real IND-CPA game with t = As + e. The middle box is game G1, in which t is uniform. The bottom box is game G2, in which u and v' are uniform. The arrow from G0 to G1 is labelled Lemma 1 with the MLWE advantage for k rows; the arrow from G1 to G2 is labelled Lemma 2 with the MLWE advantage for k + 1 rows. Beside G0 is written Pr[S0] = 1/2 plus or minus the advantage, and beside G2, Pr[S2] = 1/2 exactly.](figures/game-chain.svg)

*Figure 4. The chain of games. Each arrow changes one thing, and its cost is one module-LWE advantage.*

The triangle inequality links the ends of the chain:

$$
\begin{aligned}
\bigl|\Pr[S_0] - \tfrac{1}{2}\bigr| \le\ &\bigl|\Pr[S_0] - \Pr[S_1]\bigr|\\
+\ &\bigl|\Pr[S_1] - \Pr[S_2]\bigr|\\
+\ &\bigl|\Pr[S_2] - \tfrac{1}{2}\bigr| .
\end{aligned}
$$

The left side is the advantage of $\mathcal{A}$, and each term on the right is one hop.

> [!THEOREM] Lemma 1 (hop 1)
> $\bigl|\Pr[S_0] - \Pr[S_1]\bigr| = \mathrm{Adv}^{\mathrm{MLWE}}_{k,k,\eta}(\mathcal{B}_1)$.

> [!PROOF]
> $\mathcal{B}_1$ receives $(A, t)$ and hands $pk = (A, t)$ to $\mathcal{A}$. When $\mathcal{A}$ sends $m_0, m_1$, the distinguisher picks $b$ itself and encrypts $m_b$ with the public formula. When $\mathcal{A}$ outputs $b'$, $\mathcal{B}_1$ outputs 1 if $b' = b$ and 0 otherwise. If $t = As + e$, the view of $\mathcal{A}$ is exactly $G_0$, so $\mathcal{B}_1$ outputs 1 with probability $\Pr[S_0]$. If $t$ is uniform, the view is exactly $G_1$, and the probability is $\Pr[S_1]$. The difference of the two is the definition of $\mathcal{B}_1$'s advantage.

The proof works only because encryption needs nothing but the public key. $\mathcal{B}_1$ does not know $s$, and when $t$ is uniform there is no $s$ to know. A scheme whose encryption used the secret key could not be simulated in this way, and the hop would fail.

Every hop in every game-hopping proof follows the same pattern. To bound $\bigl|\Pr[S_i] - \Pr[S_{i+1}]\bigr|$, build a distinguisher for some problem that runs the adversary inside it. Show that the adversary's view is exactly game $G_i$ in one case of the problem and exactly game $G_{i+1}$ in the other. The difference between the two games is then the distinguisher's advantage.

> [!THEOREM] Lemma 2 (hop 2)
> $\bigl|\Pr[S_1] - \Pr[S_2]\bigr| = \mathrm{Adv}^{\mathrm{MLWE}}_{k+1,k,\eta}(\mathcal{B}_2)$.

> [!PROOF]
> In $G_1$ the vector $t$ is uniform. Stack $A^{T}$ on top of the row $t^{T}$ to get a uniform matrix $A' \in R_q^{(k+1) \times k}$. Then
> $$\begin{pmatrix} u \\ v - \lceil q/2 \rfloor m_b \end{pmatrix} = A' r + \begin{pmatrix} e_1 \\ e_2 \end{pmatrix},$$
> which is a module-LWE sample with secret $r$ and $k + 1$ rows. $\mathcal{B}_2$ receives $(A', w)$, reads $pk = (A, t)$ off the rows of $A'$, splits $w$ into $(u, v')$, and sends $\mathcal{A}$ the challenge $(u, v' + \lceil q/2 \rfloor m_b)$. If $w$ is a real sample, $\mathcal{A}$ is playing $G_1$; if $w$ is uniform, it is playing $G_2$. As in hop 1, $\mathcal{B}_2$ outputs 1 when $b' = b$.

The second hop needs $k + 1$ rows because the ciphertext holds $k + 1$ noisy equations in the $k$ unknowns of $r$: $k$ in $u$ and one more in $v$. The program checks this algebra on a toy ring with $n = 4$, $q = 97$ and $k = 2$; the key part builds $A'$ and compares both sides of the stacked equation.

```python id="hop2-key"
m = [1, 0, 1, 1]                                      # a 4-bit message
r, e1, e2 = [cbd() for _ in range(k)], [cbd() for _ in range(k)], cbd()
u = [add(dot(At[i], r), e1[i]) for i in range(k)]     # u = A^T r + e1
v = add(dot(t, r), e2, [HALF * b for b in m])         # v = t^T r + e2 + round(q/2) m

w = add(v, [-dot(s, u)[i] for i in range(n)])         # decryption: v - s^T u
print("decrypts to", [int(q // 4 < c < 3 * q // 4) for c in w], "from", m)

# hop 2: stack A^T and t^T into a (k+1) x k matrix A'; then (u, v - round(q/2) m) = A' r + (e1, e2)
A_prime = At + [t]
lhs = u + [add(v, [-HALF * b % q for b in m])]
rhs = [add(dot(A_prime[i], r), (e1 + [e2])[i]) for i in range(k + 1)]
print("A' has", len(A_prime), "rows and", len(A_prime[0]), "columns; MLWE sample matches:", lhs == rhs)

# the last game: adding a fixed value permutes Z_q, so a uniform v' stays uniform
print("shift by", HALF, "is a bijection of Z_q:", sorted((x + HALF) % q for x in range(q)) == list(range(q)))
```

```text id="hop2-out" output-of="hop2"
decrypts to [1, 0, 1, 1] from [1, 0, 1, 1]
A' has 3 rows and 2 columns; MLWE sample matches: True
shift by 49 is a bijection of Z_q: True
```

<details><summary>Full program</summary>

```python title="hop2.py"
# The algebra behind hop 2, checked on a toy ring R_q = Z_q[x]/(x^n + 1).
# Toy sizes for learning only; real systems use a vetted library.
import random

n, q, k, ETA = 4, 97, 2, 1
HALF = (q + 1) // 2                                   # round(q/2) = 49
rng = random.Random(2026)                             # fixed seed: same output every run


def mul(a, b):                                        # product in R_q: x^n wraps to -1
    c = [0] * n
    for i in range(n):
        for j in range(n):
            sign = 1 if i + j < n else -1
            c[(i + j) % n] = (c[(i + j) % n] + sign * a[i] * b[j]) % q
    return c


def add(*ps): return [sum(cs) % q for cs in zip(*ps)]
def cbd():    return [sum(rng.getrandbits(1) - rng.getrandbits(1) for _ in range(ETA)) % q for _ in range(n)]
def uniform(): return [rng.randrange(q) for _ in range(n)]
def dot(row, vec): return add(*[mul(a, b) for a, b in zip(row, vec)])


A = [[uniform() for _ in range(k)] for _ in range(k)]
s, e = [cbd() for _ in range(k)], [cbd() for _ in range(k)]
t = [add(dot(A[i], s), e[i]) for i in range(k)]       # key generation: t = A s + e
At = [[A[j][i] for j in range(k)] for i in range(k)]  # the transpose of A

m = [1, 0, 1, 1]                                      # a 4-bit message
r, e1, e2 = [cbd() for _ in range(k)], [cbd() for _ in range(k)], cbd()
u = [add(dot(At[i], r), e1[i]) for i in range(k)]     # u = A^T r + e1
v = add(dot(t, r), e2, [HALF * b for b in m])         # v = t^T r + e2 + round(q/2) m

w = add(v, [-dot(s, u)[i] for i in range(n)])         # decryption: v - s^T u
print("decrypts to", [int(q // 4 < c < 3 * q // 4) for c in w], "from", m)

# hop 2: stack A^T and t^T into a (k+1) x k matrix A'; then (u, v - round(q/2) m) = A' r + (e1, e2)
A_prime = At + [t]
lhs = u + [add(v, [-HALF * b % q for b in m])]
rhs = [add(dot(A_prime[i], r), (e1 + [e2])[i]) for i in range(k + 1)]
print("A' has", len(A_prime), "rows and", len(A_prime[0]), "columns; MLWE sample matches:", lhs == rhs)

# the last game: adding a fixed value permutes Z_q, so a uniform v' stays uniform
print("shift by", HALF, "is a bijection of Z_q:", sorted((x + HALF) % q for x in range(q)) == list(range(q)))
```

</details>

**The last game cannot be won.** In $G_2$ the value $v'$ is uniform, and adding the fixed element $\lceil q/2 \rfloor m_b$ to a uniform element gives a uniform element, because adding a constant only permutes $R_q$. The challenge $(u, v' + \lceil q/2 \rfloor m_b)$ is therefore uniform whatever $b$ is, the adversary's view does not depend on $b$, and $\Pr[S_2] = \tfrac{1}{2}$ exactly.

**Adding up the hops.** The triangle inequality and the two lemmas give

$$
\begin{aligned}
\mathrm{Adv}^{\mathrm{IND\text{-}CPA}}(\mathcal{A}) \le\ &\mathrm{Adv}^{\mathrm{MLWE}}_{k,k,\eta}(\mathcal{B}_1)\\
+\ &\mathrm{Adv}^{\mathrm{MLWE}}_{k+1,k,\eta}(\mathcal{B}_2) + 0 ,
\end{aligned}
$$

which is the theorem. Many papers state a single assumption instead of two. A distinguisher $\mathcal{B}_1'$ that receives $k + 1$ rows can drop the last row and run $\mathcal{B}_1$ on the first $k$, since those rows are themselves a real or a uniform sample with $k$ rows. So $\mathcal{B}_1'$ has the same advantage as $\mathcal{B}_1$ against the $(k+1)$-row problem. Taking $\mathcal{B}$ to be whichever of $\mathcal{B}_1'$ and $\mathcal{B}_2$ does better gives

$$
\mathrm{Adv}^{\mathrm{IND\text{-}CPA}}(\mathcal{A}) \le 2\, \mathrm{Adv}^{\mathrm{MLWE}}_{k+1,k,\eta}(\mathcal{B}) .
$$

The loss factor of 2 costs one bit. A published paper fits this whole argument into about ten lines that begin "the proof proceeds by a sequence of games", and it may compress it further to "by a standard hybrid argument". When you see that phrase, the two lemmas above, the row count of each instance and the simulation without the secret key are what it leaves out. The proof for Regev's scheme in the [learning-with-errors chapter](/learning-with-errors#security-proof) has the same structure, except that its second hop uses the leftover hash lemma where this one uses a second module-LWE instance.

<Quiz id="q7" />

<Quiz id="q8" />

## A last exercise: a bound from an imaginary paper {#exercise}

A paper on a new lattice KEM proves, in the random oracle model,

$$
\mathrm{Adv}^{\mathrm{IND\text{-}CCA}}_{\mathrm{KEM}}(\mathcal{A}) \le q_H \cdot \mathrm{Adv}^{\mathrm{MLWE}}(\mathcal{B}) + q_H \delta ,
$$

with $\mathcal{B}$ running in about the time of $\mathcal{A}$. It allows up to $q_H = 2^{64}$ hash queries and states a correctness error of $\delta = 2^{-140}$. Which way does the reduction go? How many bits of module-LWE hardness would a literal reading require for a 128-bit guarantee? How large is the statistical term, and what should you look for in the parameter section?

> [!SOLUTION] Show solution
> 1. The reduction turns any IND-CCA adversary $\mathcal{A}$ against the KEM into a module-LWE distinguisher $\mathcal{B}$. Its contrapositive says that if module-LWE is hard, the KEM is IND-CCA secure. It does not claim to solve module-LWE.
> 2. The loss factor is $L = q_H = 2^{64}$, so $\ell = 64$, and a literal 128-bit guarantee needs a problem with $s \ge 128 + 64 = 192$ bits.
> 3. The statistical term is
>    $$q_H \delta = 2^{64} \cdot 2^{-140} = 2^{-76} ,$$
>    small enough that it does not limit a 128-bit target for this many queries.
> 4. In the parameter section, look for the sentence that says how the parameters were chosen. If they were sized against the strongest known attacks on module-LWE, as for ML-KEM, the authors are treating the factor $q_H$ as an artefact of the proof, and a careful paper says so explicitly.

How the factor $q_H$ and the term $q_H \delta$ arise, and why a quantum adversary makes them worse, is the subject of the [next chapter](/reading-a-pqc-paper-oracles-and-parameters), which reads random oracles, parameter tables and a full ML-KEM theorem line by line.

## Sources {#sources}

- NIST FIPS 203, *Module-Lattice-Based Key-Encapsulation Mechanism Standard*, August 2024.
- NIST FIPS 204, *Module-Lattice-Based Digital Signature Standard*, August 2024.
- NIST FIPS 205, *Stateless Hash-Based Digital Signature Standard*, August 2024.
- Avanzi, Bos, Ducas, Kiltz, Lepoint, Lyubashevsky, Schanck, Schwabe, Seiler and Stehlé, *CRYSTALS-Kyber Algorithm Specifications and Supporting Documentation*, version 3.02, 2021.
- Lindner and Peikert, "Better Key Sizes (and Attacks) for LWE-Based Encryption", CT-RSA 2011.
- Nystrom, RFC 4231, "Identifiers and Test Vectors for HMAC-SHA-224, HMAC-SHA-256, HMAC-SHA-384, and HMAC-SHA-512", December 2005.
