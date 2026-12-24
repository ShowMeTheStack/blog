---
title: "How to Read a PQC Paper: Random Oracles, Parameters and Theorems"
slug: "reading-a-pqc-paper-oracles-and-parameters"
date: "2026-12-24"
updated: "2026-12-24"
description: "What the random oracle model gives a proof and what a quantum adversary takes away, how the one-way-to-hiding lemma turns that loss into a square root, how to read the security bits in a parameter table, and how to read a Fujisaki-Okamoto theorem line by line."
tags: [quantum-computing, post-quantum, random-oracle-model, qrom, one-way-to-hiding, fujisaki-okamoto, core-svp, ml-kem, research-skills]
series: "quantum-computing"
series_order: 40
teaches: [qc-random-oracle-model, qc-rom-observability-and-programmability, qc-rom-heuristic, qc-quantum-random-oracle-model, qc-one-way-to-hiding, qc-fo-qrom-bounds, qc-reading-parameter-tables, qc-reading-attack-and-implementation-papers, qc-standards-versus-papers, qc-reading-a-security-theorem, qc-where-pqc-papers-live]
mentions: [qc-fujisaki-okamoto-transform, qc-core-svp, qc-lattice-estimator, qc-kyberslash, qc-forking-lemma, qc-no-cloning, qc-grover-optimality, qc-phase-oracle]
prerequisites: [reading-a-pqc-paper-notation-and-games, ml-kem-fo-transform-and-hybrids, learning-with-errors, grovers-search]
merged_from: []
---

The [previous chapter](/reading-a-pqc-paper-notation-and-games) took a post-quantum paper apart: its sections, its notation, the security game it defines and the reduction that proves the game hard to win. This chapter reads the parts where post-quantum papers differ from older ones. Almost every proof for a KEM or a signature treats its hash functions as ideal random functions, and a quantum attacker changes what such a proof may assume. The security level printed in a parameter table comes from a cost model with its own conventions, and the main theorem of a KEM paper is a single inequality that repays reading phrase by phrase. It ends with other kinds of paper and where to find them.

## Why proofs pretend hashes are random {#why-idealise}

ML-KEM gets its security against chosen ciphertexts from the [Fujisaki-Okamoto transform](/ml-kem-fo-transform-and-hybrids#fo), and the transform is built from hash functions. Encapsulation derives its encryption coins from the message with one hash $G$ and the shared key with another hash $H$. Decapsulation decrypts, re-encrypts with the same coins and compares. A proof of security has to say something about $G$ and $H$.

Nobody can prove much about SHA3-256 itself: no theorem says that its outputs look random or even that its collisions are hard to find, and the mathematics for such statements about a concrete hash does not exist. A proof therefore replaces the hash by an idealised object whose behaviour is fully specified, proves the scheme secure with that object, and leaves the step from the ideal to SHA-3 as an assumption. The idealised object is called a random oracle, and every NIST post-quantum KEM and signature standard has a proof that uses one.

## The random oracle model {#rom}

> [!DEFINITION] Random oracle model (ROM)
> The hash $H : \{0,1\}^* \to \{0,1\}^n$ is a random function: every input gets its own independent, uniform $n$-bit output. Nobody, including the scheme, the adversary and the reduction, can compute $H$ from a description. Every party learns a value $H(x)$ only by sending $x$ to the oracle and receiving the answer.

Bellare and Rogaway proposed this model in 1993. Inside a proof the reduction plays the oracle, and it need not choose the whole function in advance: it keeps a table, answers a new $x$ with a fresh uniform value, and answers a repeated $x$ from the table. To the adversary this is exactly a random function.

Playing the oracle gives the reduction two powers that a real hash does not offer.

- **Observability.** The reduction sees every input the adversary hashes. If the adversary submits a ciphertext that decapsulates correctly, its message must almost certainly have been hashed, because without $G(m)$ the adversary could not have produced the right coins.
- **Programmability.** The reduction decides what the answers are, subject only to their looking uniform. It can plant a challenge value as the answer to one particular query and arrange that whatever the adversary does with that answer helps it solve a hard problem.

Observability is what lets the Fujisaki-Okamoto proof answer decapsulation queries without the secret key. When the adversary submits a ciphertext $c$, the reduction runs through its list of $G$ queries, re-encrypts each message $m$ with coins $G(m)$, and if one of them gives $c$ it returns $H(m, c)$. If none does, it rejects. A ciphertext the adversary built honestly appears in the list; a ciphertext it did not build honestly would also be rejected by the real decapsulation, except with tiny probability.

The program below plays this out. The public-key scheme is ElGamal modulo the prime 1019, small enough to read, and $G$ and $H$ are lazily sampled random functions. The adversary asks $G$ about five messages and then submits seven ciphertexts: three honest ones, three made-up pairs and one encrypted with coins that did not come from $G$. The real decapsulation uses the secret key; the simulated one sees only the adversary's queries. This toy, like every program in this chapter, is for learning, and real systems use a vetted library.

```python id="rom-core"
def decaps(c):                       # the real one: uses the secret key
    m = c[1] * pow(c[0], p - 1 - sk, p) % p
    return H((m, c)) if enc(m, G(m)) == c else None

def simulate(c, queries):            # the reduction: no key, only the list
    for m in queries:
        if enc(m, G(m)) == c:
            return H((m, c))
    return None
```

<details><summary>Full program</summary>

```python title="rom_fo.py"
import random

rng = random.Random(2026)            # fixed seed: the same run every time

class Oracle:                        # a random function, sampled lazily
    def __init__(self, size):
        self.size, self.table = size, {}
    def __call__(self, x):
        if x not in self.table:
            self.table[x] = rng.randrange(self.size)
        return self.table[x]

p, g = 1019, 2                       # toy ElGamal modulo a small prime
G, H = Oracle(p - 1), Oracle(2**32)  # G makes the coins, H the shared key
sk = rng.randrange(1, p - 1)
pk = pow(g, sk, p)

def enc(m, r):
    return (pow(g, r, p), m * pow(pk, r, p) % p)

def decaps(c):                       # the real one: uses the secret key
    m = c[1] * pow(c[0], p - 1 - sk, p) % p
    return H((m, c)) if enc(m, G(m)) == c else None

def simulate(c, queries):            # the reduction: no key, only the list
    for m in queries:
        if enc(m, G(m)) == c:
            return H((m, c))
    return None

msgs = [rng.randrange(1, p) for _ in range(5)]
for m in msgs:                       # the adversary asks G five times
    G(m)
queries = list(G.table)              # everything the adversary asked G
cts = [enc(m, G(m)) for m in msgs[:3]]                      # honest
cts += [(rng.randrange(1, p), rng.randrange(1, p)) for _ in range(3)]
cts.append(enc(rng.randrange(1, p), rng.randrange(p - 1)))  # coins not from G
real = [decaps(c) for c in cts]
fake = [simulate(c, queries) for c in cts]
print("ciphertexts:", len(cts), " accepted:", sum(k is not None for k in real))
print("simulated answers equal to real ones:", sum(a == b for a, b in zip(real, fake)))
```

</details>

```text output-of="rom_fo"
ciphertexts: 7  accepted: 3
simulated answers equal to real ones: 7
```

All seven answers agree, including the three keys. The toy rejects explicitly, by returning nothing; ML-KEM instead returns a pseudorandom key on failure, which changes the bookkeeping of the proof and leaves the idea unchanged.

### A heuristic with a good record {#heuristic}

A proof in the random oracle model is a proof about a world in which the hash is a random function. SHA3-256 is a fixed, public program, so the proof does not transfer to it with certainty. Canetti, Goldreich and Halevi showed in 1998 that the gap is real: there are schemes, built on purpose, that are secure in the ROM and insecure with every concrete hash function one might plug in. Their signature scheme behaves normally unless the message is a short program whose output agrees with the hash on that very message, and then it reveals its secret key. Against a random oracle no such message exists, but any concrete hash is itself such a program. No natural scheme contains a trap of this kind.

In practice the record is good. No natural scheme with a ROM proof has been broken because its hash was a real function, and the KEMs and signatures that the world deploys rest on ROM proofs. A careful reader takes such a proof as strong evidence that the design has no structural flaw and the step from the oracle to SHA-3 as a heuristic.

<Quiz id="q1" />

## Oracles in superposition {#qrom}

A quantum attacker holds the hash function's code, so it can build SHA3-256 as a quantum circuit and feed it a [superposition](/the-quantum-circuit-model#oracles) of inputs. A proof with only classical queries would ignore that ability. Boneh, Dagdelen, Fischlin, Lehmann, Schaffner and Zhandry therefore introduced the quantum random oracle model in 2011.

> [!DEFINITION] Quantum random oracle model (QROM)
> $H$ is a uniformly random function as in the ROM, and every party accesses it through the unitary
> $$\mathcal{O}_H : \ket{x}\ket{y} \mapsto \ket{x}\ket{y \oplus H(x)}.$$
> The adversary may apply $\mathcal{O}_H$ to any state it likes, including a superposition of all inputs.

This small change takes away three of the reduction's tools.

1. **Observability.** The reduction could keep a list only by measuring the query register. A measurement changes the state, and the adversary's later behaviour changes with it, so there is no list.
2. **Full programmability.** A classical reduction can choose the answer at a point when the adversary first asks about it, or plant a value at a point the adversary has not asked about yet. A quantum query touches every point at once, so no point is still unasked, and reprogramming a point after a superposition query can change the adversary's state in a way it can detect.
3. **Rewinding.** Many proofs for [Fiat-Shamir signatures](/lattice-signatures-from-schnorr#fiat-shamir) use the [forking lemma](/reduction-proofs#rewinding): run the adversary, rewind it to a hash query, give a different answer and collect two related forgeries. Rewinding needs a copy of the adversary's state at that query, and [no-cloning](/postulates-of-quantum-mechanics#no-cloning) forbids making one.

![Two panels. Top, the classical random oracle model: an adversary box sends a, b and c to an oracle box played by the reduction and gets H(a), H(b), H(c) back; the reduction keeps a list of every pair. Bottom, the quantum random oracle model: the adversary sends one register holding a superposition of all x through the unitary that maps x, y to x, y XOR H(x); the reduction has no list, and a box names the three lost tools: query list, reprogramming, rewinding.](figures/rom-vs-qrom.svg)

*Figure 1. In the ROM the reduction sees every query. In the QROM one query covers all inputs, and looking at it would disturb it.*

The first loss is easy to see. Take a hash with two input bits and one output bit, and let the adversary ask one question in superposition with its answer qubit in $\ket{-}$. As in the [Deutsch-Jozsa algorithm](/deutsch-jozsa-and-simon#deutsch-jozsa), the oracle writes $(-1)^{H(x)}$ onto each input, and Hadamard transforms then reveal whether $H$ is constant or balanced with certainty. A reduction that measures the input register to record the query collapses the superposition first. The program builds $\mathcal{O}_H$ as an $8 \times 8$ matrix and compares the two cases.

```python title="qrom_record.py"
import numpy as np

def oracle(f):                       # O_H|x>|y> = |x>|y XOR f(x)>, as an 8x8 matrix
    U = np.zeros((8, 8))
    for x in range(4):
        for y in range(2):
            U[2 * x + (y ^ f[x]), 2 * x + y] = 1
    return U

h = np.array([[1, 1], [1, -1]]) / np.sqrt(2)
h2 = np.kron(h, h)                   # Hadamard on both input qubits
minus = np.array([1, -1]) / np.sqrt(2)
start = np.kron(h2 @ [1, 0, 0, 0], minus)   # every x at once, answer qubit |->

def prob_00(f, record):              # one query, Hadamards, read the input register
    s = (oracle(f) @ start).reshape(4, 2)    # row x, column y
    parts = [np.outer(np.eye(4)[x], s[x]) for x in range(4)] if record else [s]
    return sum(np.sum((h2 @ part)[0] ** 2) for part in parts)

U = oracle((0, 1, 1, 0))
print("oracle is unitary:", np.allclose(U.T @ U, np.eye(8)))
for name, f in (("constant", (0, 0, 0, 0)), ("balanced", (0, 1, 1, 0))):
    print(f"{name}: P(00) = {prob_00(f, False):.2f} unrecorded,"
          f" {prob_00(f, True):.2f} recorded")
```

```text output-of="qrom_record"
oracle is unitary: True
constant: P(00) = 1.00 unrecorded, 0.25 recorded
balanced: P(00) = 0.00 unrecorded, 0.25 recorded
```

Unrecorded, the adversary always tells the two functions apart. Recorded, it sees 00 with probability 0.25 whatever $H$ is, and its advantage drops from 1 to 0. A reduction that records queries no longer simulates the adversary's world, so the adversary's success there says nothing.

<Quiz id="q2" />

## One-way to hiding {#o2h}

The replacement used most often is the **one-way-to-hiding (O2H) lemma**. Unruh introduced it in 2014, and the sharper version below appeared in 2019. It answers the question a reduction most often asks: if I change the oracle on a few inputs, how much can the adversary notice?

> [!THEOREM] The O2H lemma (Theorem 3 of Ambainis, Hamburg and Unruh)
> Let $S \subseteq X$, let $H, G : X \to Y$ be functions with $H(x) = G(x)$ for every $x \notin S$, and let $z$ be a string. Let $\mathcal{A}$ make at most $q$ quantum queries. Let $\mathcal{B}$ pick $i \in \{1, \dots, q\}$ uniformly, run $\mathcal{A}^H(z)$ until just before its $i$-th query, measure the query input register and output the result $x'$. With
> $$
> \begin{aligned}
> P_{\mathrm{left}} &= \Pr[\mathcal{A}^H(z) = 1],\\
> P_{\mathrm{right}} &= \Pr[\mathcal{A}^G(z) = 1],\\
> P_{\mathrm{guess}} &= \Pr[x' \in S],
> \end{aligned}
> $$
> we have
> $$
> \begin{aligned}
> |P_{\mathrm{left}} - P_{\mathrm{right}}| &\le 2q\sqrt{P_{\mathrm{guess}}},\\
> \big|\sqrt{P_{\mathrm{left}}} - \sqrt{P_{\mathrm{right}}}\big| &\le 2q\sqrt{P_{\mathrm{guess}}}.
> \end{aligned}
> $$

The paper states the lemma with the query depth, the number of rounds of parallel queries, which equals $q$ for an adversary that queries one input at a time.

![Two rows of q query boxes, one row labelled "A with H" and one labelled "A with G". Above them a strip of all inputs X with a small shaded region S, where H and G differ; outside S the two functions agree. In the H row, an arrow from a randomly chosen box i points to the algorithm B, which stops A just before query i, measures the input register and asks whether the result x' lies in S. Below, the inequality: the gap between P left and P right is at most 2q times the square root of P guess.](figures/o2h.svg)

*Figure 2. The O2H experiment. If the two worlds behave differently, a query measured at a random moment must land in S fairly often.*

**Reading the lemma.** Read the first inequality from right to left. If reprogramming the oracle on $S$ changes the adversary's output probability by $\epsilon$, then $\mathcal{B}$, which only stops the adversary and measures once, finds an element of $S$ with probability

$$
P_{\mathrm{guess}} \ge \left(\frac{\epsilon}{2q}\right)^{2}.
$$

In the ROM the same situation is easier. The two worlds differ only if the adversary asks about a point of $S$, so it does so with probability at least $\epsilon$, and one of its $q$ queries picked at random lies in $S$ with probability at least $\epsilon/q$. In the QROM the reduction gets only the square of $\epsilon/2q$. That square is the **quadratic loss** of QROM proofs: a security bound in the QROM typically reads $\epsilon \le 2q\sqrt{P_{\mathrm{guess}}}$ where the ROM bound would read $\epsilon \le q\,P_{\mathrm{guess}}$.

The square has a familiar source. [Grover's algorithm](/grovers-search) finds one marked input among $N$ with $q$ queries with probability about $q^2/N$, and [no algorithm does better](/grovers-search#optimality). O2H is the same phenomenon seen from the other side: a quantum adversary's ability to notice a change grows with $q$ times the amplitude on $S$, and probability is amplitude squared.

The program checks the lemma on exactly that adversary. Here $X$ has 64 inputs, $S$ is the single input 37, $H$ marks 37 and $G$ marks nothing. With $q$ queries the adversary runs $q - 1$ Grover iterations, measures, and spends its last query asking whether the measured $x$ is marked. The program records, before each query, the probability that a measurement would give 37, which is what $\mathcal{B}$ sees.

```python title="o2h_check.py"
import numpy as np

N, s = 64, 37                        # 64 inputs; S = {37}; H marks 37, G marks nothing

def run(q, marked):                  # Grover with q - 1 steps, then one classical check
    psi = np.full(N, 1 / np.sqrt(N))
    before = []                      # P(query register holds 37) just before each query
    for _ in range(q - 1):
        before.append(psi[s] ** 2)
        if marked:
            psi[s] = -psi[s]         # the phase oracle of H
        psi = 2 * psi.mean() - psi   # inversion about the mean
    before.append(psi[s] ** 2)       # measure x, then query H(x): output 1 if it is 1
    return (psi[s] ** 2 if marked else 0.0), np.mean(before)

print(" q   gap     2q*sqrt(Pg)   Pg      (gap/2q)^2")
for q in (1, 2, 4, 6):
    p_left, p_guess = run(q, True)
    p_right, _ = run(q, False)
    gap, bound = abs(p_left - p_right), 2 * q * np.sqrt(p_guess)
    assert gap <= bound and (gap / (2 * q)) ** 2 <= p_guess
    print(f"{q:2d}   {gap:.4f}  {bound:.4f}      {p_guess:.4f}  {(gap / (2 * q)) ** 2:.5f}")
```

```text output-of="o2h_check"
 q   gap     2q*sqrt(Pg)   Pg      (gap/2q)^2
 1   0.0156  0.2500      0.0156  0.00006
 2   0.1348  1.0971      0.0752  0.00114
 4   0.5914  4.1679      0.2714  0.00546
 6   0.9635  8.2931      0.4776  0.00645
```

The gap follows the Grover curve $\sin^2\big((2q - 1)\theta\big)$ with $\sin\theta = 1/8$, which is close to $(2q - 1)^2/N$ for small $q$, and it nears 1 at six queries. The lemma holds on every row, with room to spare: for this adversary the measured query lands in $S$ far more often than the guaranteed $(\mathrm{gap}/2q)^2$. A lower bound on $P_{\mathrm{guess}}$ has to hold for every adversary, including ones that spread their amplitude much more cleverly, which is why it is loose for this one.

> [!DEEPER] Going deeper: semi-classical oracles and compressed oracles
> Ambainis, Hamburg and Unruh also proved a **semi-classical** version. The reduction replaces $H$ by a punctured oracle that, on each query, measures only the single bit "is $x$ in $S$?" and otherwise answers as $H$ does. Learning one bit disturbs the state far less than measuring $x$, and the bound becomes $2\sqrt{d\,P_{\mathrm{find}}}$, where $d$ is the query depth and $P_{\mathrm{find}}$ is the probability that the punctured oracle ever fires. The factor $q$ now sits under the square root. A second tool, Zhandry's **compressed oracle** (CRYPTO 2019), shows that a reduction can after all keep a kind of query record, stored in a quantum register in the Fourier basis, without disturbing the adversary. Both tools fed the improvements in the next section.

<Quiz id="q3" />

## Fujisaki-Okamoto bounds over time {#fo-bounds}

For the Fujisaki-Okamoto transform with implicit rejection, which ML-KEM uses, the bound on the KEM's chosen-ciphertext advantage depends on three quantities: the IND-CPA advantage $\epsilon$ against the underlying public-key scheme, its decryption failure probability $\delta$, and the number $q$ of hash queries. The shape of that bound improved several times between 2017 and 2022.

| Model and technique | Bound, up to constants | Loss in $\epsilon$ | Reference |
|---|---|---|---|
| ROM | $\epsilon + q\delta$ | tight | Hofheinz, Hövelmanns, Kiltz 2017 |
| QROM, first proof | $q\sqrt{q^2\delta + q\sqrt{\epsilon}}$ | fourth root, $\times q^{3/2}$ | Hofheinz, Hövelmanns, Kiltz 2017 |
| QROM, O2H | $q\sqrt{\epsilon} + q\sqrt{\delta}$ | square root, $\times q$ | Jiang, Zhang, Chen, Wang, Ma 2018 |
| QROM, semi-classical O2H | $\sqrt{q\epsilon} + q^2\delta$ | square root, $\times \sqrt{q}$ | Ambainis, Hamburg, Unruh 2019; Bindel et al. 2019 |
| QROM, measure-and-reprogram | close to $\epsilon$ for some variants | nearly tight, with extra assumptions | Saito, Xagawa, Yamakawa 2018; Kuchta et al. 2020; Don et al. 2022 |

Each paper and each variant of the transform has its own constants, so compare only the shapes. To see how much the shape matters, ask how small $\epsilon$ must be for the KEM bound to stay below $2^{-128}$ when the adversary makes $q = 2^{64}$ queries, ignoring constants and the $\delta$ terms.

- ROM: $\epsilon \le 2^{-128}$.
- Semi-classical O2H: $\sqrt{q\epsilon} \le 2^{-128}$ gives $q\epsilon \le 2^{-256}$, so $\epsilon \le 2^{-320}$.
- O2H: $q\sqrt{\epsilon} \le 2^{-128}$ gives $\sqrt{\epsilon} \le 2^{-192}$, so $\epsilon \le 2^{-384}$.
- First QROM proof: $q^{3/2}\epsilon^{1/4} \le 2^{-128}$ gives $\epsilon^{1/4} \le 2^{-224}$, so $\epsilon \le 2^{-896}$.

![Horizontal bar chart. For each bound, a bar whose length is the number of bits of advantage the underlying scheme must have so that the KEM bound stays below 2 to the minus 128 with q equal to 2 to the 64 queries. ROM: 128. Semi-classical O2H: 320. O2H: 384. First QROM proof: 896. The ROM bar is short and the first QROM bar runs almost the full width.](figures/fo-bounds.svg)

*Figure 3. How small the IND-CPA advantage must be under each bound shape, for a KEM bound of $2^{-128}$ with $q = 2^{64}$.*

Taken literally, even the best general QROM bound would demand parameters far larger than any that are deployed. The ML-KEM designers do not size their parameters from the QROM theorem. They argue that no known quantum attack exploits the square-root gap, which they regard as a weakness of the proof technique, and they choose parameters from the estimated hardness of MLWE. Look for a sentence saying so in the parameters section of any lattice KEM paper. A tight QROM proof for the exact transform in ML-KEM, without extra assumptions, is still an open problem.

<Quiz id="q4" />

## Reading a parameter table {#parameters}

The security levels in a lattice paper come from the core-SVP cost model, introduced with NewHope in 2016 and explained in the chapters on [BKZ](/lattices#bkz) and on [estimating LWE attacks](/learning-with-errors#attacks). In one sentence: an attack that needs BKZ with block size $\beta$ is charged the cost of a single SVP call in dimension $\beta$, which is $2^{0.292\beta}$ classically and $2^{0.265\beta}$ quantumly. The model ignores the number of SVP calls, the memory and every polynomial factor. It undercounts the attacker's work on purpose, so that an improvement in those neglected parts cannot invalidate the claim. Later quantum analyses lower the quantum exponent to $0.257$ (Chailloux and Loyer, 2021).

Here is Table 4 of the Kyber specification (version 3.02, from NIST's third round), under the FIPS 203 names.

| | ML-KEM-512 | ML-KEM-768 | ML-KEM-1024 |
|---|---|---|---|
| module rank $k$ | 2 | 3 | 4 |
| noise $\eta_1$ | 3 | 2 | 2 |
| BKZ block size $\beta$ | 406 | 626 | 878 |
| core-SVP bits, classical | 118 | 183 | 256 |
| core-SVP bits, quantum | 107 | 166 | 232 |
| NIST category | 1 (AES-128) | 3 (AES-192) | 5 (AES-256) |

For ML-KEM-768, $0.292 \times 626 \approx 183$ and $0.265 \times 626 \approx 166$. The table's bits come from the exponents with more digits, rounded down, so a product of three-figure constants can miss by one. The exponents are $\tfrac12 \log_2 \tfrac32$ for the classical sieve and $\tfrac12 \log_2 \tfrac{13}{9}$ for the quantum one, and the program checks all six entries.

```python title="core_svp.py"
from math import floor, log2

C_CL = log2(3 / 2) / 2               # classical sieve: (3/2)^(beta/2) = 2^(0.2925 beta)
C_QU = log2(13 / 9) / 2              # quantum sieve: (13/9)^(beta/2) = 2^(0.2653 beta)
TABLE = {"ML-KEM-512": (406, 118, 107), "ML-KEM-768": (626, 183, 166),
         "ML-KEM-1024": (878, 256, 232)}   # beta and the published bits

print(f"exponents: {C_CL:.4f} classical, {C_QU:.4f} quantum")
for name, (beta, cl, qu) in TABLE.items():
    rough = 0.292 * beta, 0.265 * beta
    exact = floor(C_CL * beta), floor(C_QU * beta)
    assert exact == (cl, qu)         # the published table, digit for digit
    print(f"{name:12s} beta={beta}  three figures: {rough[0]:.2f}, {rough[1]:.2f}"
          f"  rounded down: {exact[0]}, {exact[1]}")
print(f"quantum/classical: {C_QU / C_CL:.3f}")
```

```text output-of="core_svp"
exponents: 0.2925 classical, 0.2653 quantum
ML-KEM-512   beta=406  three figures: 118.55, 107.59  rounded down: 118, 107
ML-KEM-768   beta=626  three figures: 182.79, 165.89  rounded down: 183, 166
ML-KEM-1024  beta=878  three figures: 256.38, 232.67  rounded down: 256, 232
quantum/classical: 0.907
```

The ML-KEM-768 row shows the trap: rounding down $182.79$ gives 182, while the table says 183, because $0.2925 \times 626$ is just above 183.

Three comments belong next to this table.

- **The 118 for ML-KEM-512 has a condition.** It counts the rounding noise that compression adds to the ciphertext as part of the LWE noise, which is fully justified only under a mild Learning-With-Rounding assumption. Without it, the specification quotes 118 bits for attacks on the public key and 112 for attacks on the ciphertext.
- **118 is below 128 on purpose.** A category 1 scheme must cost an attacker no less than a key search on AES-128. Core-SVP ignores the memory, the number of SVP calls and the polynomial factors, all of which a real attack pays, and the designers argue that once these are counted the attack costs more than AES-128 key search. Whether that margin is comfortable was one of the most discussed questions of the standardisation.
- **The quantum column is only about 9 percent lower.** The ratio of the exponents is $0.2653/0.2925 \approx 0.907$. Quantum computers speed up only the search inside the sieve, which is why lattice schemes are considered post-quantum.

The numbers also move with research. The best sieving exponent fell from $0.415$ in 2008 to $0.292$ in 2016, and a paper from 2019 or 2025 may quote a different number of bits for the same parameters because it uses a newer cost model. Always check which model a table uses.

**The lattice estimator.** The tool most papers use for these numbers is the lattice estimator of Albrecht and coauthors, an open-source Sage program. Its input is an LWE instance: the dimension $n$, the modulus $q$, the error distribution $\chi$ and the number of samples $m$. Its output, for each attack (the primal attack through unique-SVP embedding, the dual attack and others), is the block size and the cost under a named cost model such as ADPS16 (core-SVP), MATZOV or ChaLoy21.

**Decoding a parameter sentence.** A sentence such as "Against the primal attack, ML-KEM-768 requires $\beta = 626$, giving $2^{183}$ classical and $2^{166}$ quantum core-SVP; the dual attack is not better" now reads in full. The primal attack is the unique-SVP embedding; $\beta = 626$ is the block size BKZ needs to find the planted short vector; the bits are $0.292\beta$ and $0.265\beta$ in the ADPS16 model; and the authors also ran the dual attack and found it more expensive. Reproducing such a table with the estimator, then changing one assumption and watching the bits move, is a good first research exercise.

<Quiz id="q5" />

## Attack papers, implementation papers and standards {#other-papers}

Not every paper proves a theorem, and a standard is a different kind of document altogether.

**Attack papers.** Ask four questions of any attack.

1. What does the attacker get: only the public key, a decryption oracle, timing measurements, physical access, the ability to inject faults?
2. Which parameters fall: every parameter set, or only toy sizes?
3. Was the attack implemented and run, or only estimated?
4. Is there a fix that keeps the scheme?

The Castryck-Decru attack on SIDH (EUROCRYPT 2023) answers them in the most damaging way: the public key alone, every parameter set, implemented and run, and no fix, which is why SIKE was withdrawn ([the SIKE chapter](/code-based-crypto-and-isogenies#sidh) tells the story). The phrase "we break" can mean practical key recovery or a distinguisher with advantage $2^{-100}$ that no one will ever run, and the abstract may not say which.

**Implementation papers.** These make a different promise: a benchmark table with cycle counts on a named processor, or, for an attack, the number of measured traces needed. Their vocabulary comes from side-channel work.

> [!DEFINITION] Implementation vocabulary
> - **Constant time**: the running time, the memory addresses touched and the branches taken do not depend on secret data ([constant-time programming](/constant-time-programming)).
> - **Masking**: each secret value is split into random shares that combine to the secret, so that no single intermediate value reveals it ([masking in software](/masking-in-software)).
> - **Profiling attack**: the attacker trains a model of the leakage on a device it controls and applies it to traces from the target ([template and profiled attacks](/template-and-profiled-attacks)).
> - **Fault injection**: a glitch in voltage, clock or electromagnetic field makes the device compute wrongly, and the wrong output leaks the secret ([fault models](/fault-models)).

The weakest link is rarely the mathematical one. ML-KEM-512 fails to decrypt an honest ciphertext with probability about $2^{-139}$, a number papers analyse carefully. Yet [KyberSlash](/ml-kem-fo-transform-and-hybrids#silicon), a division whose running time depended on secret data in several implementations, recovered keys in practice.

**Standards.** FIPS 203, 204 and 205 are specifications. They contain no theorem and no proof; they contain exact algorithms down to the byte, parameter tables and the checks an implementation must perform. Read the standard to implement the algorithm or to check an implementation, and read the paper to learn why the design is secure. The two also differ in small ways, such as which hash is used where, the exact variant of the transform and the input checks, so keep both at hand.

<Quiz id="q6" />

## Reading a security theorem phrase by phrase {#theorem}

Here is the kind of main theorem a lattice KEM paper states, in a form whose constants vary between revisions of the papers.

> [!THEOREM] IND-CCA security of the KEM (illustrative)
> For every adversary $\mathcal{A}$ against the KEM that asks $G$ and $H$ at most $q_{\mathrm{ROM}}$ times in total, there is an adversary $\mathcal{B}$ against MLWE with
> $$
> \begin{aligned}
> &\mathrm{Adv}^{\mathrm{IND\text{-}CCA}}_{\mathrm{KEM}}(\mathcal{A})\\
> &\quad \le 3\,\mathrm{Adv}^{\mathrm{MLWE}}_{k+1,k,\eta}(\mathcal{B})\\
> &\qquad + q_{\mathrm{ROM}}\,\delta .
> \end{aligned}
> $$
> If $\mathcal{A}$ makes at most $q_{\mathrm{QROM}}$ quantum queries, then
> $$
> \begin{aligned}
> &\mathrm{Adv}^{\mathrm{IND\text{-}CCA}}_{\mathrm{KEM}}(\mathcal{A})\\
> &\quad \le 4\,q_{\mathrm{QROM}}\sqrt{\mathrm{Adv}^{\mathrm{MLWE}}_{k+1,k,\eta}(\mathcal{B})}\\
> &\qquad + 8\,q_{\mathrm{QROM}}^2\,\delta .
> \end{aligned}
> $$

Take it phrase by phrase.

**"IND-CCA security of the KEM."** The game is the chosen-ciphertext game for KEMs from the [previous chapter](/reading-a-pqc-paper-notation-and-games): the adversary gets a challenge ciphertext and a key that is either the real one or random, may ask for decapsulations of any other ciphertext, and must say which. The hashes are ideal.

**"At most $q_{\mathrm{ROM}}$ queries."** An adversary that runs for time $2^{128}$ makes at most $2^{128}$ queries, so $q_{\mathrm{ROM}} \le 2^{128}$ is the natural value to plug in for a category 1 claim.

**"There is an adversary $\mathcal{B}$."** A complete paper also bounds the running time of $\mathcal{B}$, typically $\mathrm{Time}(\mathcal{B}) \approx \mathrm{Time}(\mathcal{A}) + q\,t_{\mathrm{Enc}}$, where $t_{\mathrm{Enc}}$ is the time of one encryption. The time loss is small; the cost of the reduction is in the advantage.

**"$3\,\mathrm{Adv}^{\mathrm{MLWE}}_{k+1,k,\eta}$."** The constant counts the places where the proof replaces something by uniform randomness using MLWE: two in the IND-CPA proof of the underlying scheme and one more in the Fujisaki-Okamoto part. A factor of 3 costs $\log_2 3 \approx 1.58$ bits, under two bits of security. The subscripts name the MLWE instance to feed to the estimator: $k + 1$ samples of module rank $k$ with noise parameter $\eta$. There are $k + 1$ samples because the ciphertext hop hides $k$ polynomials of $u$ and one of $v$ at once.

**"$q_{\mathrm{ROM}}\,\delta$."** Every hash query gives the adversary one more try at a decryption failure, and a ciphertext that fails reveals something about the secret key. With $\delta = 2^{-139}$ and $q_{\mathrm{ROM}} = 2^{128}$ the term is $2^{-11}$, which is far from negligible if read literally. The usual argument is that whether a ciphertext fails depends on the secret key, so the attacker cannot test its candidates offline; it learns about a failure only by sending the ciphertext to the key holder, and NIST's call for proposals allowed designers to assume at most $2^{64}$ such decapsulation queries.

**"$4\,q_{\mathrm{QROM}}\sqrt{\cdot}$."** The square root comes from O2H, and so does one factor of $q$, from the $2q$ in the lemma. To see what it means, take $q_{\mathrm{QROM}} = 2^{64}$ and ask for a KEM advantage of at most $2^{-128}$:

$$
\begin{aligned}
4 \cdot 2^{64}\sqrt{\mathrm{Adv}^{\mathrm{MLWE}}} &\le 2^{-128}\\
\sqrt{\mathrm{Adv}^{\mathrm{MLWE}}} &\le 2^{-194}\\
\mathrm{Adv}^{\mathrm{MLWE}} &\le 2^{-388}.
\end{aligned}
$$

No parameter set is designed to give an MLWE advantage of $2^{-388}$, and none needs to. The designers' argument from [the section on Fujisaki-Okamoto bounds](#fo-bounds) applies: the square root is treated as an artefact of the proof technique.

**"$8\,q_{\mathrm{QROM}}^2\,\delta$."** In the ROM each query tests one candidate ciphertext. A quantum adversary can run Grover's search over its hash queries, so $q$ queries examine about $q^2$ candidates. This term is why ML-KEM's $\delta$ is much smaller than a designer worried only about classical attackers would choose. With $q_{\mathrm{QROM}} = 2^{64}$ and $\delta = 2^{-139}$ it is $2^{3} \cdot 2^{128} \cdot 2^{-139} = 2^{-8}$.

**Promises and omissions.** In the ROM, any adversary that breaks the KEM gives an MLWE distinguisher of nearly the same strength. In the QROM the guarantee is weaker: ignoring the $\delta$ term, the distinguisher's advantage is at least $(\mathrm{Adv}_{\mathrm{KEM}}/4q)^2$. The theorem does not say that MLWE is hard; that is the assumption, supported by the attack estimates of [the parameter-table section](#parameters). It is silent about timing and power leaks, coding errors and weak randomness, where deployed systems have actually broken.

<Quiz id="q7" />

## Where papers live {#where-papers-live}

**Preprints.** Nearly every cryptography paper appears first on the IACR ePrint archive (eprint.iacr.org), free and with an RSS feed. Numbers combine the year with a running count, so the Castryck-Decru attack on SIDH is 2022/975. An ePrint paper has not been reviewed until a conference or journal accepts it.

**Discussion.** NIST's pqc-forum mailing list carries the public discussion of the standardisation, and its archive records why decisions were taken.

**Conferences.** The venue tells you what kind of review a paper had. Crypto, Eurocrypt and Asiacrypt are the IACR flagship conferences; PKC and TCC focus on public-key cryptography and on theory; CHES and its journal TCHES cover implementations and side channels; PQCrypto is devoted to post-quantum cryptography; the IEEE and ACM security conferences carry deployment studies.

**Standards.** FIPS 203, 204 and 205 define ML-KEM, ML-DSA and SLH-DSA. FIPS 206, for FN-DSA (from Falcon), had not been published as of December 2026. NIST SP 800-208 covers the stateful hash-based signatures, NIST IR 8547 sets out the transition timeline, and IETF drafts specify the use of the new algorithms in TLS, SSH and X.509 certificates.

**Code.** Working code lives in the Open Quantum Safe project and its library liboqs, in the reference implementations from the NIST submissions, in the now archived PQClean collection, and in the lattice estimator.

The words a paper uses name ideas this series has already built.

| The paper says | It means | Built in |
|---|---|---|
| security game | a probability experiment | [security games](/security-games) |
| reduction | an algorithm that uses the adversary as an oracle | [reduction proofs](/reduction-proofs) |
| QROM, O2H | an oracle queried in superposition; Grover's quadratic law | [this chapter](#o2h) |
| core-SVP | the cost of BKZ | [lattices](/lattices#bkz) |
| the main theorem | the FO transform applied to the proven scheme | [ML-KEM](/ml-kem-fo-transform-and-hybrids#fo) |

**How to start.** Seven entry points, from easiest to hardest:

1. Reproduce one number of the Kyber table with the lattice estimator.
2. Implement ML-KEM-512 from FIPS 203 and compare its outputs with NIST's known-answer test vectors.
3. Follow the pqc-forum for about a month before you try answering a question.
4. Review a NIST or IETF draft; an ambiguity in a byte encoding is a real contribution.
5. Take a proof that says "by a standard hybrid argument" and write the hybrid out.
6. Attack a toy LWE instance with $n = 30$ by the primal attack, scale it up, and compare your running times with the estimator.
7. Pick an open question: tight QROM proofs, the cost of sieving once memory is counted, the margin of ML-KEM-512, side-channel resistance of Falcon's Gaussian sampler, or smaller post-quantum signatures.

<Quiz id="q8" />

## A last exercise: a tighter theorem {#exercise}

Suppose a new paper proves the QROM bound

$$
\mathrm{Adv}^{\mathrm{IND\text{-}CCA}}_{\mathrm{KEM}} \le 2q\,\mathrm{Adv}^{\mathrm{MLWE}} + q^2\delta
$$

for the exact ML-KEM transform. Would ML-KEM's parameters change, and which part of the designers' argument would still be needed?

> [!SOLUTION] Show solution
> 1. The parameters would not change. They were chosen from the estimated cost of attacks on MLWE, computed with the lattice estimator.
> 2. The square root disappears, so the designers' argument that the square-root loss is an artefact of the proof becomes unnecessary.
> 3. The factor $q$ in front of the MLWE advantage remains. With $q = 2^{64}$ and a target of $2^{-128}$ the theorem would ask for $\mathrm{Adv}^{\mathrm{MLWE}} \le 2^{-193}$, still beyond what the parameters are designed for, so the same kind of argument (no known attack uses the $q$ queries to gain this factor) is still needed.
> 4. The term $q^2\delta$ is unchanged, and so is the reasoning about decapsulation queries that keeps it harmless.

The next chapter, [post-quantum migration in practice](/post-quantum-migration-in-practice), leaves the papers and turns to the systems that have to adopt these algorithms.

## Sources {#sources}

- Bellare and Rogaway, "Random Oracles Are Practical: A Paradigm for Designing Efficient Protocols", ACM CCS 1993.
- Canetti, Goldreich and Halevi, "The Random Oracle Methodology, Revisited", STOC 1998.
- Boneh, Dagdelen, Fischlin, Lehmann, Schaffner and Zhandry, "Random Oracles in a Quantum World", ASIACRYPT 2011.
- Unruh, "Revocable Quantum Timed-Release Encryption", EUROCRYPT 2014.
- Ambainis, Hamburg and Unruh, "Quantum Security Proofs Using Semi-Classical Oracles", CRYPTO 2019.
- Zhandry, "How to Record Quantum Queries, and Applications to Quantum Indifferentiability", CRYPTO 2019.
- Hofheinz, Hövelmanns and Kiltz, "A Modular Analysis of the Fujisaki-Okamoto Transformation", TCC 2017.
- Jiang, Zhang, Chen, Wang and Ma, "IND-CCA-Secure Key Encapsulation Mechanism in the Quantum Random Oracle Model, Revisited", CRYPTO 2018.
- Bindel, Hamburg, Hövelmanns, Hülsing and Persichetti, "Tighter Proofs of CCA Security in the Quantum Random Oracle Model", TCC 2019.
- Saito, Xagawa and Yamakawa, "Tightly-Secure Key-Encapsulation Mechanism in the Quantum Random Oracle Model", EUROCRYPT 2018.
- Kuchta, Sakzad, Stehlé, Steinfeld and Sun, "Measure-Rewind-Measure: Tighter Quantum Random Oracle Model Proofs for One-Way to Hiding and CCA Security", EUROCRYPT 2020.
- Don, Fehr, Majenz and Schaffner, "Online-Extractability in the Quantum Random-Oracle Model", EUROCRYPT 2022.
- Alkim, Ducas, Pöppelmann and Schwabe, "Post-quantum Key Exchange: A New Hope", USENIX Security 2016.
- Nguyen and Vidick, "Sieve Algorithms for the Shortest Vector Problem Are Practical", Journal of Mathematical Cryptology, 2008.
- Becker, Ducas, Gama and Laarhoven, "New Directions in Nearest Neighbor Searching with Applications to Lattice Sieving", SODA 2016.
- Laarhoven, "Search Problems in Cryptography", PhD thesis, Eindhoven University of Technology, 2016.
- Chailloux and Loyer, "Lattice Sieving via Quantum Random Walks", ASIACRYPT 2021.
- Avanzi, Bos, Ducas, Kiltz, Lepoint, Lyubashevsky, Schanck, Schwabe, Seiler and Stehlé, "CRYSTALS-Kyber Algorithm Specifications and Supporting Documentation", version 3.02, 2021.
- Albrecht, Player and Scott, "On the Concrete Hardness of Learning with Errors", Journal of Mathematical Cryptology, 2015, and the lattice estimator.
- Castryck and Decru, "An Efficient Key Recovery Attack on SIDH", EUROCRYPT 2023.
- NIST, "Submission Requirements and Evaluation Criteria for the Post-Quantum Cryptography Standardization Process", 2016.
- NIST FIPS 203, 204 and 205, 2024; NIST SP 800-208, 2020; NIST IR 8547.
