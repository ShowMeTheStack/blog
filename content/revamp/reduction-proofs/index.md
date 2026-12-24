---
title: "Reduction Proofs: How Cryptographers Prove a Scheme Secure"
slug: "reduction-proofs"
date: "2026-12-24"
updated: "2026-12-24"
description: "How a security proof turns any attack on a scheme into an attack on a hard problem: the parts of a reduction, a complete proof for a stream cipher built from a PRG, game hopping and the CTR-mode bound, rewinding and the forking lemma, and why the tightness of a proof decides how much security a key size really buys."
tags: [cryptography, provable-security, reductions, game-hopping, ctr-mode, forking-lemma, concrete-security, tightness]
series: "cryptography"
series_order: 12
teaches: [crypto-reduction-proof, crypto-reduction-components, crypto-prg-stream-cipher-reduction, crypto-game-hopping, crypto-ctr-security-proof, crypto-reduction-pitfalls, crypto-rewinding-forking-lemma, crypto-concrete-security, crypto-tight-reductions]
mentions: [ddh-assumption, elgamal-encryption, schnorr-signatures, rsa-fdh, ggm-prf, random-oracle-model, prp-prf-switching]
prerequisites: [security-games, indistinguishability-and-unforgeability, probability-for-cryptographers]
merged_from: []
---

The last two chapters made security precise: a scheme is secure when every efficient adversary has negligible advantage in its security game. A definition says what we want, but it does not tell us whether a particular scheme has the property. We cannot test a scheme against every adversary, because every program that could be written is a possible adversary.

Cryptographers answer the question with a **reduction**. They pick a problem that is believed to be hard, such as telling the output of a pseudorandom generator from random bits, and show that any adversary that wins the scheme's game could be turned into an algorithm that solves the problem. This chapter builds the idea from a picture to a complete proof, then to the game-hopping style used in research papers, and ends with the question an engineer cares about most: how much security a proof actually delivers for a given key size.

**Prerequisites:** [the security game and advantage](/security-games), [IND-EAV, IND-CPA and unforgeability](/indistinguishability-and-unforgeability), and the union bound and birthday bound from [probability for cryptographers](/probability-for-cryptographers). Two examples use cyclic groups and generators from [groups for cryptography](/groups-for-cryptography).

## What a security theorem promises {#theorem-shape}

Nearly every theorem in modern cryptography has the same shape: if assumption $X$ holds, then scheme $Y$ meets security definition $Z$. A typical example reads "if the decisional Diffie-Hellman problem is hard in the group, then ElGamal encryption is IND-CPA secure." The assumption is the part nobody can prove. No one knows how to prove that any standard problem is hard, since a proof would settle P versus NP along the way. What the theorem does is move our trust from a complicated scheme onto one simple, heavily studied problem.

> [!DEFINITION] Decisional Diffie-Hellman (DDH)
> Let $g$ generate a cyclic group of prime order $p$. A DDH instance is a tuple $(g, g^a, g^b, Z)$ with $a$ and $b$ uniform modulo $p$, where either $Z = g^{ab}$ or $Z = g^c$ for a fresh uniform $c$. The DDH assumption says that no efficient algorithm tells the two cases apart with non-negligible advantage.

The proof of such a theorem argues by contradiction, in three moves.

1. Assume there is an efficient adversary $\mathcal{A}$ that wins the game of definition $Z$ against $Y$ with non-negligible advantage $\varepsilon$.
2. Build from it an efficient algorithm $\mathcal{B}$ that solves the hard problem $\mathsf{P}$ of assumption $X$ with a non-negligible advantage $\varepsilon'$.
3. Conclude that either $\mathsf{P}$ is easy, which contradicts $X$, or the adversary $\mathcal{A}$ cannot exist.

The algorithm $\mathcal{B}$ is the **reduction**, also called the simulator. We say that the security of $Y$ reduces to the hardness of $\mathsf{P}$. The word "reduce" points the same way as in complexity theory: solving $\mathsf{P}$ is reduced to the task of breaking $Y$, so breaking $Y$ takes at least as much work as solving $\mathsf{P}$.

The important detail is that $\mathcal{B}$ uses $\mathcal{A}$ as a black box. It hands $\mathcal{A}$ inputs and reads its outputs, and it never looks at how $\mathcal{A}$ works. One construction of $\mathcal{B}$ therefore covers every efficient adversary at once, including attacks that nobody has thought of yet. A list of attacks that failed can never give that guarantee.

![At the top, a box labelled challenger of the hard problem P. An arrow labelled instance goes down into a large box labelled reduction B, and an arrow labelled solution comes back up. Inside B, a box labelled simulator: keys, oracles, challenge sends answers and the challenge c star down to a box labelled adversary A, run as a black box. A sends its queries and its guess b prime up to a second box inside B labelled extractor: output becomes a solution.](figures/reduction.svg)

*Figure 1. The reduction wraps the adversary. The outside world sees an algorithm for P; the adversary sees the game it was built to win.*

Two more features make reductions useful in practice. They are **constructive**: $\mathcal{B}$ is an explicit algorithm, so the theorem comes with formulas for $\mathcal{B}$'s running time and advantage in terms of $\mathcal{A}$'s. If someone finds a faster factoring algorithm, the formulas say exactly how much security each scheme proved from factoring loses. They are also **modular**: a protocol built from a cipher, a MAC and a key exchange gets one reduction per component, and the separate bounds are added up at the end.

<Quiz id="q1" />

## The parts of a reduction {#four-parts}

The reduction plays two roles at the same time. Facing outward, it is an algorithm for $\mathsf{P}$: it receives an instance from $\mathsf{P}$'s challenger and must return an answer. Facing inward, it acts as the challenger of $\mathcal{A}$'s game. The adversary expects a public key, answers to its oracle queries and a challenge, all distributed as in the real game. The reduction does not have the scheme's secret key, so it must produce all of this from the structure of the instance, and it must hide the instance inside what it shows $\mathcal{A}$, so that $\mathcal{A}$'s success gives away the solution. Taking the instance and planting it in the adversary's view is called **embedding**.

Two pictures help. The first is a translator standing between two people who do not share a language: the challenger asks questions about $\mathsf{P}$, the adversary only understands questions about $Y$, and $\mathcal{B}$ translates in both directions. The second is a locked safe. The reduction holds a safe it cannot open (the instance). The adversary is a burglar who can open only one make of lock, so the reduction fits the safe with a front that looks exactly like that make. When the burglar opens it, the reduction reads what is inside. The disguise has to be convincing, because a burglar who notices something odd may simply leave.

Every reduction proof, short or long, contains four parts.

1. **The assumption.** Which problem $\mathsf{P}$ is hard, and what advantage counts as solving it.
2. **The simulator.** How $\mathcal{B}$ builds every input $\mathcal{A}$ sees from the instance, together with a proof that $\mathcal{A}$'s view has the same distribution as in the real game, or one that differs only with small probability.
3. **The advantage analysis.** A relation between $\varepsilon'$ and $\varepsilon$. The best case is $\varepsilon' = \varepsilon$; such a reduction is called **tight**.
4. **The running time.** Usually $\mathcal{B}$ runs $\mathcal{A}$ once and does a polynomial amount of extra work per query, so $\mathcal{B}$ is efficient whenever $\mathcal{A}$ is.

The simulator carries two duties that are easy to forget. It must answer queries consistently, giving the same answer to a repeated question and using the same values everywhere they appear in the real game. It must also be able to turn $\mathcal{A}$'s output into a solution; a perfect simulation is useless if $\mathcal{A}$'s answer tells $\mathcal{B}$ nothing about the instance.

<Quiz id="q2" />

## A complete proof: the stream cipher from a PRG {#prg-stream-cipher}

The first full proof uses the simplest assumption in symmetric cryptography. A **pseudorandom generator** (PRG) is a deterministic function $G:\{0,1\}^\lambda \to \{0,1\}^\ell$ with $\ell > \lambda$. It stretches a short uniform seed into a longer string, and it is secure if no efficient distinguisher $\mathcal{D}$ can tell $G(k)$, for a uniform seed $k$, from a uniform string $r$ of length $\ell$. The distinguisher's advantage is

$$
\begin{aligned}
\mathrm{Adv}^{\mathrm{PRG}}_G(\mathcal{D}) = \bigl|&\Pr[\mathcal{D}(G(k)) = 1]\\
-\,&\Pr[\mathcal{D}(r) = 1]\bigr|.
\end{aligned}
$$

The [next chapter](/pseudorandomness) studies PRGs properly; this one needs only the definition.

The scheme $\Pi_G$ is the one-time pad with the pad replaced by $G(k)$. The key is a uniform $k \in \{0,1\}^\lambda$, a message $m$ has $\ell$ bits, encryption is $c = m \oplus G(k)$, and decryption is $m = c \oplus G(k)$. The key is shorter than the message, which the one-time pad does not allow, so perfect secrecy is lost and computational security has to take its place.

> [!THEOREM] Stream cipher from a PRG
> If $G$ is a secure PRG, then $\Pi_G$ is IND-EAV secure. For every adversary $\mathcal{A}$ there is a distinguisher $\mathcal{B}$ with
>
> $$\mathrm{Adv}^{\text{IND-EAV}}_{\Pi_G}(\mathcal{A}) \le \mathrm{Adv}^{\mathrm{PRG}}_G(\mathcal{B})$$
>
> and $\mathrm{Time}(\mathcal{B}) = \mathrm{Time}(\mathcal{A}) + O(\ell)$.

Recall the IND-EAV game: $\mathcal{A}$ picks two messages $m_0, m_1$ of length $\ell$, receives $c^* = \mathrm{Enc}_k(m_b)$ for a hidden coin $b$, and outputs a guess $b'$. Its advantage is $|\Pr[b' = b] - 1/2|$. We may assume $\mathcal{A}$ wins with probability $1/2 + \varepsilon$ for $\varepsilon \ge 0$: an adversary that wins less than half the time can flip its guess, which gives an adversary with the same advantage that wins more than half the time.

> [!PROOF]
> The distinguisher $\mathcal{B}$ receives an $\ell$-bit string $z$ that is either $G(k)$ or uniform. It does not know which. It proceeds as follows.
>
> 1. Run $\mathcal{A}$ and receive its messages $m_0, m_1$.
> 2. Pick a uniform coin $b$.
> 3. Give $\mathcal{A}$ the challenge $c^* = m_b \oplus z$.
> 4. Receive $\mathcal{A}$'s guess $b'$ and output 1 if $b' = b$, else 0.
>
> **Case $z = G(k)$.** Then $c^*$ is exactly an encryption of $m_b$ under a uniform key, so $\mathcal{A}$ is playing the real IND-EAV game and $\Pr[\mathcal{B} = 1] = \Pr[\mathcal{A}\text{ wins}] = 1/2 + \varepsilon$.
>
> **Case $z$ uniform.** Then $c^* = m_b \oplus z$ is a one-time pad encryption, uniform whatever $b$ is. The adversary's view is independent of $b$, so its guess matches $b$ with probability exactly $1/2$.
>
> Subtracting the two cases gives $\mathrm{Adv}^{\mathrm{PRG}}_G(\mathcal{B}) = \varepsilon$. For the time, $\mathcal{B}$ runs $\mathcal{A}$ once, computes one $\ell$-bit XOR, flips one coin and makes one comparison, which is $\mathrm{Time}(\mathcal{A}) + O(\ell)$. If $\varepsilon$ were non-negligible, $\mathcal{B}$ would break $G$.

The pattern is worth remembering, because almost every proof in this series repeats it. The reduction never learns which case it is in. It plants $z$ where the keystream belongs and lets the adversary's success reveal the case: a real instance makes the real game, and a fake instance makes a game that nobody can win. Figure 2 shows the construction.

![The string z, either G(k) or uniform, enters the box distinguisher B on the left. Inside B four steps are stacked: get m0, m1; flip a coin b; c star equals m sub b XOR z; output whether b prime equals b. Arrows connect the steps with a box labelled A, IND-EAV on the right: m0, m1 come from A, c star goes to A, b prime comes back. Below B, a green box reads z = G(k): real game, Pr[B = 1] = one half plus epsilon, and a red box reads z uniform: one-time pad, Pr[B = 1] = one half.](figures/prg-reduction.svg)

*Figure 2. The distinguisher uses its input as the keystream. Only in the real case can the adversary do better than guessing.*

This reduction is tight: $\varepsilon' = \varepsilon$ and the time grows only by $O(\ell)$. A PRG with $\lambda$-bit security therefore gives a stream cipher with $\lambda$-bit security, with nothing lost in between.

The program below runs the whole proof on a toy small enough to enumerate. The PRG takes an 8-bit seed and returns 12 bits: eleven come from SHA-256 of the seed, and the last is the AND of two seed bits, which is 1 for only a quarter of the seeds. The adversary exploits that flaw. Its messages differ only in the last bit, and it guesses that the last ciphertext bit equals $b$, which is right whenever the weak bit is 0. Against the real cipher it therefore wins with probability $3/4$, so $\varepsilon = 1/4$. Like every program in this series, it is a toy for learning; real systems use a vetted library.

```python title="stream_reduction.py"
# A flawed toy PRG, an adversary against the stream cipher built on it, and the reduction B
# that turns the adversary into a PRG distinguisher. A learning toy: real systems use a vetted library.
import hashlib
from fractions import Fraction

LAM, ELL = 8, 12                       # seed bits, output bits

def G(k):                              # 11 bits from SHA-256, then one weak bit
    h = int.from_bytes(hashlib.sha256(bytes([k])).digest()[:2], "big") >> 5
    return (h << 1) | (k & (k >> 1) & 1)    # last bit: AND of two seed bits

def A(c):                              # messages 0 and 1 differ in the last bit;
    return c & 1                       # A guesses that the last ciphertext bit is b

def B(z, b):                           # the reduction, with its own coin b
    c_star = (0b000000000000, 0b000000000001)[b] ^ z    # z is the keystream
    return 1 if A(c_star) == b else 0

def pr_B(zs):                          # exact Pr[B = 1] over every z in zs and both b
    return Fraction(sum(B(z, b) for z in zs for b in (0, 1)), 2 * len(zs))

real, rand = pr_B([G(k) for k in range(2 ** LAM)]), pr_B(range(2 ** ELL))
print("Pr[B = 1 | z = G(k)]  =", real)
print("Pr[B = 1 | z uniform] =", rand)
print("PRG advantage of B    =", real - rand)
```

```text output-of="stream_reduction"
Pr[B = 1 | z = G(k)]  = 3/4
Pr[B = 1 | z uniform] = 1/2
PRG advantage of B    = 1/4
```

The probabilities are exact fractions because the program tries all 256 seeds and all 4,096 strings of 12 bits. The distinguisher's advantage of $1/4$ is the adversary's advantage against the cipher, as the theorem says.

<Quiz id="q3" />

## Game hopping {#game-hopping}

The PRG proof needed one step. For larger schemes, a single jump from the real game to an algorithm for $\mathsf{P}$ becomes hard to write and harder to check. The standard remedy, set out by Victor Shoup in a 2004 tutorial and by Bellare and Rogaway in their code-based framework at EUROCRYPT 2006, is to move from the real game to an ideal one in small steps called **hops**.

Game $G_0$ is the real security game. Each game $G_i$ changes one thing in $G_{i-1}$. The last game $G_n$ is built so that the adversary's advantage in it is 0, for example because the challenge no longer depends on $b$. Write $p_i$ for the probability that $\mathcal{A}$ wins $G_i$, and call $\varepsilon_i = |p_{i-1} - p_i|$ the gap of hop $i$. Since $p_n = 1/2$, the triangle inequality gives

$$
\begin{aligned}
\mathrm{Adv}(\mathcal{A}) &= |p_0 - p_n|\\
&\le \varepsilon_1 + \varepsilon_2 + \dots + \varepsilon_n .
\end{aligned}
$$

If there are polynomially many hops and each gap is negligible, the sum is negligible. Every hop is one of three kinds.

- **Computational hop.** The two games differ by swapping a primitive for its ideal version, such as replacing $F_k(x)$ by a truly random function $f(x)$. The gap is bounded by a small reduction, as in the last section: a distinguisher that plays $G_{i-1}$ or $G_i$ depending on what its oracle is. The gap is at most that distinguisher's advantage against the primitive.
- **Statistical hop.** The two games behave identically unless a particular **bad event** $E$ happens, for example two encryptions using the same counter value. Then $\varepsilon_i \le \Pr[E]$, a fact known as the fundamental lemma of game playing, and $\Pr[E]$ is bounded by counting, often with the birthday bound.
- **Bridging hop.** The game is rewritten without changing any distribution, so $\varepsilon_i = 0$ and no assumption is used. A typical one replaces $m_b \oplus r$ by $r$ when $r$ is uniform and used nowhere else, since both are uniform strings.

Bridging hops cost nothing, and they make the other hops easy to read, because each important change can then be isolated in a game of its own.

<Quiz id="q4" />

## CTR mode in three games {#ctr-proof}

Counter mode turns a function on $n$-bit blocks into an encryption scheme for long messages. Let $F$ be a pseudorandom function (PRF) family, keyed functions $F_k:\{0,1\}^n \to \{0,1\}^n$ that no efficient algorithm with oracle access can tell from a truly random function. To encrypt a message of $\ell$ blocks $m_1, \dots, m_\ell$, pick a uniform $n$-bit value $\mathit{ctr}$ and send

$$
\begin{aligned}
c = \mathit{ctr} \,\|\, &(m_1 \oplus F_k(\mathit{ctr}+1)) \,\|\, \cdots\\
\|\, &(m_\ell \oplus F_k(\mathit{ctr}+\ell)),
\end{aligned}
$$

with the additions taken modulo $2^n$. In the IND-CPA game the adversary may ask for encryptions of messages of its choice. Suppose it sees $q$ ciphertexts in all, the challenge included, each at most $\ell$ blocks long. The proof takes three games, drawn in Figure 3.

**Game 0** is the real IND-CPA game for CTR with $F_k$.

**Game 1** replaces $F_k$ by a truly random function $f$, which the challenger samples lazily: the first time a counter value is used it picks a uniform block and records it, and later uses of the same value read the table. This is a computational hop. A distinguisher $\mathcal{B}$ with an oracle $\mathcal{O}$ runs Game 0 for $\mathcal{A}$ with $\mathcal{O}$ in place of $F_k$ and outputs 1 if $\mathcal{A}$ wins. When $\mathcal{O}$ is $F_k$ this is Game 0, and when $\mathcal{O}$ is $f$ it is Game 1, so $\varepsilon_1 \le \mathrm{Adv}^{\mathrm{PRF}}_F(\mathcal{B})$. Its time is $\mathcal{A}$'s plus one oracle call per block.

**Game 2** gives every block a fresh uniform pad, even when a counter value has been used before. Games 1 and 2 behave identically unless some counter value appears twice across the whole experiment, so this is a statistical hop with $\varepsilon_2 \le \Pr[E]$, where $E$ is that repeat. In Game 2 the challenge is a uniform counter followed by message blocks XORed with fresh uniform pads, which is uniform whatever $b$ is, so the adversary's advantage is 0.

![Three boxes stacked vertically. Game 0, real CTR with F sub k, has an arrow down to Game 1, random function f; beside the arrow: computational hop, epsilon 1 at most the PRF advantage of B. Game 1 has an arrow down to Game 2, fresh uniform pads; beside it: statistical hop, epsilon 2 at most (q l) squared over 2 to the n plus 1. Beside Game 2: c star independent of b, advantage 0. A wide box at the bottom reads: advantage against CTR at most epsilon 1 plus epsilon 2.](figures/ctr-games.svg)

*Figure 3. The CTR proof as a chain of games. The first hop pays for the PRF assumption and the second for repeated counters.*

The bad event needs a count. Within one ciphertext the $\ell$ counters $\mathit{ctr}+1, \dots, \mathit{ctr}+\ell$ are distinct. Two counter values from different ciphertexts are equal with probability $1/2^n$, because the starting counters are independent and uniform. There are $q\ell$ counter values in total, so the union bound over all pairs gives

$$
\Pr[E] \le \binom{q\ell}{2}\frac{1}{2^n} \le \frac{(q\ell)^2}{2^{n+1}} .
$$

> [!THEOREM] Security of CTR mode
> For every IND-CPA adversary $\mathcal{A}$ that sees $q$ ciphertexts of at most $\ell$ blocks each, there is a PRF distinguisher $\mathcal{B}$, running in roughly the time of $\mathcal{A}$, for which
>
> $$\mathrm{Adv}^{\text{IND-CPA}}_{\mathrm{CTR}[F]}(\mathcal{A}) \le \mathrm{Adv}^{\mathrm{PRF}}_F(\mathcal{B}) + \frac{(q\ell)^2}{2^{n+1}} .$$

The split is typical: a computational hop that pays for the assumption, then a statistical hop that pays for a bad event. The second term does not depend on $F$ at all. It is the price of choosing counters at random, and no improvement in the block cipher removes it.

With AES-128 the block is $n = 128$ bits. An application that encrypts $q = 2^{20}$ messages of $\ell = 2^{10}$ blocks each has $(q\ell)^2 = 2^{60}$, and dividing by $2^{129}$ leaves a birthday term of $2^{-69}$. The program below computes the same bound and checks it on a toy with 16-bit blocks, $q = 8$ ciphertexts and $\ell = 4$ blocks each, where the exact chance of a repeated counter can be counted and also observed in 200,000 random trials.

```python title="ctr_bound.py"
# The birthday term of the CTR-mode bound: the exact chance that a counter value repeats,
# a simulation with random counters, and the bound. A learning toy only.
import random
from fractions import Fraction
from math import comb, factorial, log2

def bound(n, q, l):                    # (q l)^2 / 2^(n+1)
    return Fraction((q * l) ** 2, 2 ** (n + 1))

def exact(n, q, l):                    # q random runs of l counters on a circle of 2^n values
    N = 2 ** n
    return 1 - Fraction(N * factorial(q - 1) * comb(N - q * l + q - 1, q - 1), N ** q)

def simulate(n, q, l, trials, rng):
    N, bad = 2 ** n, 0
    for _ in range(trials):
        starts = [rng.randrange(N) for _ in range(q)]
        bad += len({(s + i) % N for s in starts for i in range(1, l + 1)}) < q * l
    return bad / trials

n, q, l = 16, 8, 4
print(f"exact     {float(exact(n, q, l)):.5f}")
print(f"simulated {simulate(n, q, l, 200_000, random.Random(2026)):.5f}")
print(f"bound     {float(bound(n, q, l)):.5f}")
print(f"AES-128, q = 2^20, l = 2^10: bound = 2^{log2(bound(128, 2**20, 2**10)):.0f}")
```

```text output-of="ctr_bound"
exact     0.00299
simulated 0.00294
bound     0.00781
AES-128, q = 2^20, l = 2^10: bound = 2^-69
```

The bound is safe but loose: it is about 2.6 times the exact value. Two runs of $\ell$ counters overlap only when their starting points are fewer than $\ell$ apart, which happens with probability $(2\ell - 1)/2^n$, and summing that over the $\binom{q}{2}$ pairs of ciphertexts gives $28 \cdot 7 / 65536 \approx 0.00299$. A proof only needs an upper bound, and the simpler one is easier to check.

> [!DEEPER] Going deeper
> AES is a permutation, so the assumption it is believed to meet is pseudorandom permutation (PRP) security, while the CTR proof asks for a PRF. The PRP/PRF switching lemma, proved with the same game-playing tools, says that for $Q$ oracle queries the two advantages differ by at most $Q^2/2^{n+1}$, because a random permutation and a random function look the same until the function repeats an output. Here $Q = q\ell$, so using AES adds a second term of the same size and the total birthday cost becomes $2 \cdot 2^{-69} = 2^{-68}$.

<Quiz id="q5" />

## Mistakes that break a reduction {#pitfalls}

Most wrong security proofs fail in one of four ways.

**Inconsistent simulation.** The adversary's view must match the real game in every detail it could check. A repeated oracle query gets the same answer, which is why Game 1 above keeps a table. Values that appear in several places must be the same values. A DDH reduction for ElGamal, for instance, must publish $g^a$ from its instance as the public key and build the challenge from $g^b$ and $Z$ of the same instance. If it generated a public key of its own, $Z$ would have no relation to that key and $\mathcal{A}$'s answer would say nothing about $Z$.

**Skipping the running time.** A reduction that takes exponential time contradicts nothing, because exponential-time algorithms for $\mathsf{P}$ are already known. The danger is greatest when the reduction reruns the adversary, as in the next section: each rerun multiplies the time.

**Embedding where the adversary never looks.** The instance must sit where $\mathcal{A}$'s success depends on it. If $\mathcal{B}$ places it in the answer to one oracle query and $\mathcal{A}$ wins by using a different one, $\mathcal{B}$ learns nothing. When $\mathcal{B}$ has to guess which of $q$ queries matters, it is right with probability $1/q$, and that factor belongs in the advantage analysis.

**Ignoring bad events.** A simulation that differs from the real game in rare cases, such as a repeated counter or a query that $\mathcal{B}$ cannot answer, is acceptable only if the probability of those cases is bounded and added to the result.

> [!DEEPER] Going deeper
> The ElGamal reduction has exactly the shape of the PRG proof. ElGamal with secret key $x$ and public key $h = g^x$ encrypts a group element $m$ as $(g^r, h^r m)$. Given a DDH instance $(g, g^a, g^b, Z)$, the reduction publishes $h = g^a$, gives the adversary $c^* = (g^b, Z \cdot m_b)$ and outputs 1 if the adversary guesses $b$. When $Z = g^{ab}$, $c^*$ is a real encryption with $r = b$. When $Z$ is uniform, $Z \cdot m_b$ is uniform and hides $b$ completely. The DDH advantage of the reduction equals the IND-CPA advantage of the adversary, and the instance is used consistently: the same $g^a$ in the key and the same $g^b$ and $Z$ in the challenge.

## Rewinding and the forking lemma {#rewinding}

Some reductions need two related answers from the adversary. Signatures in the random-oracle model are the standard example, where the hash function is modelled as a random function that the reduction answers itself. A forger outputs one forged signature, and one signature reveals nothing about the key, but two related signatures can.

**Rewinding** works like this. The reduction runs $\mathcal{A}$ with fixed random coins and records everything. It then returns to an earlier point, usually one of $\mathcal{A}$'s hash queries, gives a different answer, and lets $\mathcal{A}$ run on. Because the coins are the same, everything before the fork happens exactly as before, and only the part after it can change.

Schnorr signatures show why that is enough. The signer has a secret $x$ and public key $y = g^x$ in a group of prime order. To sign $m$ it picks a random $r$, computes $R = g^r$ and the hash $c = H(m, R)$, and outputs $(R, s)$ with $s = r + cx$ modulo the group order; a verifier checks that $g^s = R \cdot y^c$. Suppose the forger produces two valid signatures with the same $R$ but different hash answers $c \ne c'$. Then $g^s = R y^c$ and $g^{s'} = R y^{c'}$, so $g^{s - s'} = y^{c - c'}$, and

$$
x = \frac{s - s'}{c - c'} \bmod \text{order}.
$$

The program below runs this on a toy: the subgroup of order 11 inside the integers modulo 23, with $g = 2$ and $y = 13$. The forger stands in for any successful attacker. In the toy it happens to know the key, but the reduction only sees its outputs. The reduction answers the hash query with 3 on the first run and, after rewinding, with 8.

```python title="forking.py"
# Rewinding a toy Schnorr forger. Two forgeries with the same R and different hash
# answers give the secret key. Group of order 11 inside Z_23; a learning toy only.
import random

p, q, g = 23, 11, 2
y = 13                                 # public key; B does not know its discrete log

def forger(coins, H):                  # stands in for any successful forger
    r = coins.randrange(1, q)
    R = pow(g, r, p)
    c = H("pay Bob 5", R)              # the hash query at which B forks
    s = (r + c * 7) % q                # 7: the key, hidden inside this toy forger
    return R, c, s

def run(answer):                       # B replays the same coins, programs the hash
    return forger(random.Random(2026), lambda m, R: answer)

first, second = run(3), run(8)         # the second run is the rewind
for R, c, s in (first, second):
    assert pow(g, s, p) == R * pow(y, c, p) % p        # both forgeries verify
(R1, c1, s1), (R2, c2, s2) = first, second
x = (s1 - s2) * pow(c1 - c2, -1, q) % q
print(f"run 1: R = {R1}, c = {c1}, s = {s1}")
print(f"run 2: R = {R2}, c = {c2}, s = {s2}")
print(f"extracted x = {x}, and g^x mod p = {pow(g, x, p)} = y")
```

```text output-of="forking"
run 1: R = 4, c = 3, s = 1
run 2: R = 4, c = 8, s = 3
extracted x = 7, and g^x mod p = 13 = y
```

Both runs use the same $R = 4$ because the coins were replayed. The reduction computes $(1 - 3)/(3 - 8) \bmod 11$, which is $9 \cdot 2 = 18 \equiv 7$, and $2^7 = 128 = 5 \cdot 23 + 13$ confirms the key.

A real forger does not always succeed, and the reduction does not know in advance at which hash query the forgery will be anchored. The **forking lemma** of Pointcheval and Stern (Journal of Cryptology, 2000) handles both. In the general form later given by Bellare and Neven, if $\mathcal{A}$ forges with probability $\varepsilon_{\mathcal{A}}$ while making $q$ hash queries, the rewinding reduction obtains two forgeries at the same query with probability

$$
\varepsilon_{\mathcal{B}} \ge \frac{\varepsilon_{\mathcal{A}}^2}{q} - \frac{1}{|\mathcal{H}|},
$$

where $\mathcal{H}$ is the set of possible hash values, typically $\{0,1\}^{2\lambda}$. The factor $1/q$ comes from not knowing which query to fork at, and the square from needing both runs to succeed at the same query. The reduction runs the forger twice, so its time roughly doubles. Both costs belong in the analysis, and the next two sections show what they do to key sizes.

> [!DEEPER] Going deeper
> The usual shorthand calls the Schnorr proof a "$1/q$ loss", and the tightness section uses that count. The square makes the true guarantee weaker. Solving the bound for the forger gives $\varepsilon_{\mathcal{A}} \le \sqrt{q(\varepsilon_{\mathcal{B}} + 1/|\mathcal{H}|)}$. If every discrete-logarithm solver of the relevant running time has success at most $2^{-128}$ and the forger makes $q = 2^{30}$ hash queries, the proof only guarantees $\varepsilon_{\mathcal{A}} \le 2^{-49}$, far from the $2^{-98}$ that the $1/q$ count suggests. Bellare and Dai found a way around rewinding: they prove Schnorr signatures tightly secure from the multi-base discrete logarithm problem, a variant of the discrete logarithm problem that they also study.

<Quiz id="q6" />

## Asymptotic and concrete security {#concrete}

The definitions in the earlier chapters are **asymptotic**: a scheme is secure if no probabilistic polynomial-time adversary has non-negligible advantage as a function of the security parameter $\lambda$. That style composes well, since a polynomial-time reduction that runs a polynomial-time adversary is still polynomial time and a polynomial sum of negligible gaps is negligible, and it gives a clean line between secure and insecure.

It says nothing about key sizes, though. An advantage of at most $2^{-\sqrt{\lambda}}$ is negligible, because it eventually falls below every inverse polynomial. At $\lambda = 128$ it is about $2^{-11.3}$, which is no protection at all, and pushing it down to $2^{-100}$ takes $\lambda = 10{,}000$. An asymptotic theorem would call both schemes secure.

**Concrete security**, developed for symmetric encryption by Bellare, Desai, Jokipii and Rogaway in 1997, keeps track of the resources instead: the adversary's running time $t$ and its number of queries $q$, with the bound written as a function of them,

$$
\mathrm{Adv}_\Pi(t, q) \le f\bigl(\mathrm{Adv}_{\text{assumption}}(t'), q\bigr).
$$

Both theorems in this chapter are already in this form. The PRG theorem gives $t' = t + O(\ell)$ with no loss, and the CTR theorem names its birthday term exactly. This is the form used in applied cryptography, and parameter recommendations for AES, SHA-3 and the post-quantum standards rest on concrete analyses of this kind. A concrete statement can also separate kinds of resources, for example allowing an attacker $2^{80}$ queries to an online encryption oracle, which a server can limit, and $2^{128}$ steps of offline computation, which nobody can limit.

To use such a bound, one needs a number for the assumption. AES is a pseudorandom permutation (PRP): a keyed permutation that no efficient algorithm with oracle access can tell from a uniformly random permutation. For AES-128 the best generic attack is trying all $2^{128}$ keys, and the best published structural attack, the biclique attack, needs about $2^{126.1}$ operations, so it saves under two bits. The working assumption is therefore

$$
\mathrm{Adv}^{\mathrm{PRP}}_{\text{AES-128}}(t, q) \le \frac{t}{2^{128}} .
$$

For an attacker with $t = 2^{80}$ steps that is $2^{-48}$. The CTR theorem needs a PRF, and replacing the PRP by a PRF costs a further switching term of about $(q\ell)^2 / 2^{n+1}$, the same size as the birthday term $2^{-69}$, so the bound is roughly $2^{-48} + 2 \cdot 2^{-69}$, and the $2^{-48}$ term dominates.

## Tightness: how many bits a proof keeps {#tightness}

A reduction with $\varepsilon' = \varepsilon$ and about the same running time loses nothing. A looser one has $\varepsilon' = \varepsilon / L$ for a **loss factor** $L$, often the number of queries. Suppose the assumption gives $\kappa$ bits of security, meaning every solver running in time $t$ has $\varepsilon' \le t/2^\kappa$. Then any adversary against the scheme has

$$
\varepsilon \le L \cdot \frac{t}{2^{\kappa}} = \frac{t}{2^{\kappa - \log_2 L}} ,
$$

so the proof guarantees only $\kappa - \log_2 L$ bits. A loss of $L = q = 2^{30}$ turns a 128-bit assumption into a 98-bit guarantee, since $128 - \log_2 2^{30} = 98$. In the Schnorr case, a discrete-logarithm problem with success bound $2^{-128}$ gives, through the $1/q$ count with $q = 2^{30}$ hash queries, a forgery bound of about $2^{-128} \cdot 2^{30} = 2^{-98}$. Figure 4 shows the pattern.

![Five horizontal bars on a scale from 0 to 128 bits. The top bar, for a tight reduction with loss factor 1, reaches 128. The next bars, for loss factors 2 to the 10, 2 to the 20, 2 to the 30 (labelled Schnorr, q = 2 to the 30) and 2 to the 40, reach 118, 108, 98 and 88.](figures/tightness-bits.svg)

*Figure 4. Every factor of two in a reduction's loss costs one bit of guaranteed security.*

Known reductions vary widely in their losses.

| Result | Assumption | Loss |
|---|---|---|
| stream cipher from a PRG | PRG | none (tight) |
| CTR mode from a PRF | PRF | none, plus the birthday term |
| GGM PRF built from a PRG | PRG | a factor $n$, the input length |
| Schnorr signatures | discrete log, random oracle | about $1/q$, $q$ hash queries |
| RSA-FDH signatures | RSA, random oracle | about $1/q$ |

GGM is the Goldreich-Goldwasser-Micali tree construction, which turns a length-doubling PRG into a PRF and is taken up in the next chapter. RSA-FDH is the full-domain-hash signature scheme: hash the message to a full-size element of the RSA modulus and apply the RSA private operation to it.

A designer who takes a loss seriously has two remedies. One is a larger group or modulus, so that $\kappa - \log_2 L$ reaches the target; recovering 128 bits after losing 30 needs a problem with 158-bit security. The other is a tighter proof, such as the Bellare-Dai proof for Schnorr signatures, often under a different assumption. Practitioners disagree about whether a loss reflects a real weakness or only the limits of current proof techniques, but the proof itself guarantees only the reduced number, and a parameter choice that ignores the loss has stepped outside what was proved.

<Quiz id="q7" />

<Quiz id="q8" />

## Exercise: how many messages a 64-bit block allows {#exercise}

Older block ciphers such as Triple DES have 64-bit blocks. An application uses one in CTR mode with random counters and encrypts messages of $\ell = 2^{10}$ blocks (8 KiB each). The designers want the birthday term of the CTR bound to stay at most $2^{-33}$. How many messages may it encrypt under one key, and how does that compare with a 128-bit block?

> [!SOLUTION] Show solution
> 1. The condition is $(q\ell)^2 / 2^{n+1} \le 2^{-33}$ with $n = 64$, so $(q\ell)^2 \le 2^{65 - 33} = 2^{32}$.
> 2. Taking square roots, $q\ell \le 2^{16}$.
> 3. With $\ell = 2^{10}$, $q \le 2^{16 - 10} = 2^6 = 64$ messages, only 512 KiB of data under one key.
> 4. With $n = 128$ the same steps give $(q\ell)^2 \le 2^{129 - 33} = 2^{96}$, so $q\ell \le 2^{48}$ and $q \le 2^{38}$ messages.
>
> $$\frac{2^{38}}{2^{6}} = 2^{32}$$
>
> The wider block allows $2^{32}$ times as many messages for the same guarantee, which is why 64-bit block ciphers must change keys very often. The PRF term plays no part here: the limit comes from the statistical hop alone.

The [next chapter](/pseudorandomness) turns to the assumptions these proofs rest on: what makes a generator or a function pseudorandom, and how one primitive is built from another.
