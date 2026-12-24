---
title: "Learning With Errors"
slug: "learning-with-errors"
date: "2026-12-24"
updated: "2026-12-24"
description: "Why linear equations modulo q become hard once every equation is slightly wrong, how Regev built public-key encryption from that, the game-based proof of its security, the ring and module versions behind ML-KEM, the related SIS and NTRU problems, and how the 118-bit estimate for ML-KEM-512 is computed."
tags: [quantum-computing, post-quantum, lattices, learning-with-errors, regev-encryption, ring-lwe, module-lwe, sis, ntru, lattice-estimator]
series: "quantum-computing"
series_order: 32
teaches: [qc-lwe-problem, qc-search-decision-lwe, qc-regev-encryption, qc-regev-ind-cpa-proof, qc-leftover-hash-lemma, qc-lwe-parameter-tension, qc-ring-lwe, qc-negacyclic-multiplication, qc-module-lwe, qc-sis, qc-ntru, qc-primal-attack, qc-core-svp, qc-lattice-estimator]
mentions: [qc-number-theoretic-transform, qc-centred-binomial-noise, ml-kem, ml-dsa, fn-dsa, bkz, ind-cpa, game-hopping, statistical-distance]
prerequisites: [lattices, harvest-now-decrypt-later, what-shor-breaks]
merged_from: []
---

RSA, Diffie-Hellman and elliptic curves all fall to Shor's algorithm. ML-KEM, the key-encapsulation standard NIST chose to replace them, rests on a problem that sounds almost too simple: solve a system of linear equations modulo a number $q$ when every equation is off by a little. This chapter builds that problem from school algebra, follows Oded Regev's construction of public-key encryption from it, proves the scheme secure with a sequence of games, adds the polynomial structure that makes it fast, and ends with the calculation behind a security figure such as "118 bits".

**Prerequisites:** [Lattices and basis reduction](/lattices) for lattices, BKZ and the shortest vector problem; [modular arithmetic](/modular-arithmetic) and [modular inverses](/gcd-and-modular-inverses#inverse); the [IND-CPA game](/indistinguishability-and-unforgeability#ind-cpa), [game hopping](/reduction-proofs#game-hopping) and [statistical distance](/probability-for-cryptographers#statistical-distance); and [what Shor's algorithm breaks](/what-shor-breaks).

## Linear equations modulo a prime are easy {#exact}

Choose a prime $q$. All arithmetic takes place in $\mathbb{Z}_q = \{0, 1, \dots, q-1\}$, so each sum and each product is reduced modulo $q$. Someone picks a secret vector $s \in \mathbb{Z}_q^n$ and publishes rows $a_i \in \mathbb{Z}_q^n$ together with the exact values

$$
b_i = \langle a_i, s \rangle \bmod q .
$$

Each pair $(a_i, b_i)$ is one linear equation in the $n$ unknown entries of $s$. With $n$ independent equations there is exactly one solution, and Gaussian elimination finds it exactly as it does over the real numbers. The one change is division: dividing by $c$ means multiplying by the inverse $c^{-1}$, the number with $c \cdot c^{-1} \equiv 1 \pmod q$. Because $q$ is prime, every nonzero element has an inverse. With a composite modulus, elements that share a factor with $q$ have none, and elimination can get stuck.

Take $q = 7$ and the three equations

$$
\begin{aligned}
2s_1 + s_2 + 3s_3 &\equiv 3,\\
s_1 + 4s_2 + 2s_3 &\equiv 6,\\
3s_1 + 2s_2 + 5s_3 &\equiv 1 .
\end{aligned}
$$

Put the second equation first and call it (I), since its leading coefficient is already 1; the other two become (II) and (III). Subtracting $2 \cdot$(I) from (II) gives $-7s_2 - s_3 \equiv -9$, which modulo 7 is $0 \cdot s_2 + 6s_3 \equiv 5$. Subtracting $3 \cdot$(I) from (III) gives $-10s_2 - s_3 \equiv -17$, which is $4s_2 + 6s_3 \equiv 4$. Now divide:

$$
\begin{aligned}
6^{-1} &= 6 \quad (36 = 35 + 1),\\
s_3 &= 5 \cdot 6 = 30 \equiv 2,\\
4^{-1} &= 2 \quad (8 = 7 + 1),\\
4s_2 &\equiv 4 - 12 = -8 \equiv 6,\\
s_2 &\equiv 12 \equiv 5,\\
s_1 &\equiv 6 - 4 \cdot 5 - 2 \cdot 2 = -18 \equiv 3 .
\end{aligned}
$$

The secret is $(3, 5, 2)$. The first equation checks: $6 + 5 + 6 = 17 \equiv 3$. The program below does the same elimination and then tries all $7^3$ vectors to confirm that no other one fits.

```python title="solve_mod_q.py"
# Gauss-Jordan elimination modulo a prime q, checked against a search of every vector.
from itertools import product


def solve(A, b, q):
    n = len(A)
    M = [row[:] + [bi] for row, bi in zip(A, b)]
    for c in range(n):
        p = next(r for r in range(c, n) if M[r][c] % q)   # a row with a nonzero pivot
        M[c], M[p] = M[p], M[c]
        inv = pow(M[c][c], -1, q)                         # dividing = multiplying by the inverse
        M[c] = [x * inv % q for x in M[c]]
        for r in range(n):
            if r != c:
                f = M[r][c]
                M[r] = [(x - f * y) % q for x, y in zip(M[r], M[c])]
    return [row[n] for row in M]


if __name__ == "__main__":
    A, b, q = [[2, 1, 3], [1, 4, 2], [3, 2, 5]], [3, 6, 1], 7
    print("elimination finds s =", solve(A, b, q))
    fits = [v for v in product(range(q), repeat=3)
            if all(sum(a * x for a, x in zip(row, v)) % q == bi for row, bi in zip(A, b))]
    print("vectors that fit all three equations, out of", q ** 3, ":", fits)
```

```text id="solve-out"
elimination finds s = [3, 5, 2]
vectors that fit all three equations, out of 343 : [(3, 5, 2)]
```

Elimination costs about $n^3$ operations. For $n = 1000$ that is about $10^9$ multiplications, a moment's work for a computer. The method succeeds because every step, subtracting a multiple of one row from another or multiplying a row by an inverse, is exact. A problem this easy can carry no cryptography, and the next section shows how little it takes to break the method.

<Quiz id="q1" />

## A little noise changes everything {#noise}

Now add a small error $e_i$ to each published value:

$$
b_i = \langle a_i, s \rangle + e_i \bmod q ,
$$

where $e_i$ is drawn from a distribution $\chi$ of small integers, for example uniform on $\{-1, 0, 1\}$, or a rounded Gaussian a few units wide. Run elimination again. Subtracting $2 \cdot$(I) from (II) leaves the error $e_2 - 2e_1$, so the error has grown. Multiplying a row by an inverse multiplies its error too, and in a large field the inverse of a random element is itself a random element, so a small error becomes an arbitrary one. At the end, each recovered coordinate has the form

$$
\hat{s}_j = s_j + \sum_i c_{ji} e_i \bmod q ,
$$

where the $c_{ji}$ are entries of the inverse matrix and look random. Even with every $e_i = \pm 1$, a sum of more than a handful of such terms is spread almost uniformly over $\mathbb{Z}_q$, so $\hat{s}_j$ tells the solver nothing about $s_j$. The program repeats the experiment on random $6 \times 6$ systems modulo 97 and records where the error in the first coordinate lands.

<details><summary>Full program</summary>

```python title="noisy.py"
# The same elimination on noisy equations modulo q = 97: the error lands anywhere in Z_q.
import random
from collections import Counter
from solve_mod_q import solve

q, n, systems = 97, 6, 4850
rng = random.Random(2026)                    # fixed seed, so every run prints the same lines
s = [rng.randrange(q) for _ in range(n)]
miss = Counter()
for t in range(systems):
    A = [[rng.randrange(q) for _ in range(n)] for _ in range(n)]
    e = [rng.choice((-1, 0, 1)) for _ in range(n)]
    b = [(sum(a * x for a, x in zip(row, s)) + ei) % q for row, ei in zip(A, e)]
    try:
        found = solve(A, b, q)
    except StopIteration:                    # no inverse exists: skip this system
        continue
    if t == 0:
        print("secret s :", s)
        print("errors e :", e)
        print("found    :", found)
    miss[(found[0] - s[0]) % q] += 1
print("solved", sum(miss.values()), "systems; the error in s_1 took", len(miss), "of the", q, "values")
print("rarest value seen", min(miss.values()), "times, commonest", max(miss.values()), "times")
```

</details>

```text id="noisy-out"
secret s : [15, 40, 64, 65, 82, 13]
errors e : [0, -1, 1, 1, 0, 0]
found    : [77, 29, 50, 63, 77, 40]
solved 4806 systems; the error in s_1 took 97 of the 97 values
rarest value seen 33 times, commonest 64 times
```

Errors of size one moved every coordinate far from the secret, and over all the systems the error took every one of the 97 values with roughly equal frequency (about 50 times each).

Other repairs fail as well. Guessing the errors works in principle, but $m$ equations with errors in $\{-1, 0, 1\}$ have $3^m$ error patterns, and for $m = 100$ that is about $5 \times 10^{47}$. Averaging many equations, which removes noise over the real numbers, fails modulo $q$ because values wrap around: a residue of 96 might be a large number or a small negative one, and the average mixes the two. The best known approach to unstructured LWE is lattice reduction, whose cost grows exponentially in $n$.

### The picture in one dimension {#one-dimension}

With a single unknown the problem can be drawn. Take $q = 23$ and $s = 5$. Without noise the points $(a, 5a \bmod 23)$ lie on a line that wraps around at 23, and any one point with $a \ne 0$ gives the secret: from $a = 2$ and $b = 10$ the solver computes $s = 10 \cdot 2^{-1} = 10 \cdot 12 = 120 \equiv 5$. With noise, the point for $a = 2$ reads 11, and the same computation gives $11 \cdot 12 = 132 \equiv 17$, which is wrong. The point for $a = 3$ reads 14 instead of 15, and the one for $a = 5$ reads 1 instead of 2.

![A scatter plot for a from 0 to 22 and b from 0 to 22. Grey rings mark b = 5a mod 23; they lie on five parallel dashed segments because the line wraps at 23. Blue dots mark the noisy values, each on its ring or one step above or below it.](figures/lwe-scatter.svg)

*Figure 1. LWE with one unknown, q = 23 and s = 5: exact points on the wrapped line (rings) and noisy samples (dots).*

In one dimension the eye finds the line at once. In several hundred dimensions there is nothing to look at, and the same small errors hide the secret completely.

> [!DEFINITION] Learning with errors (LWE)
> Fix $n$, a modulus $q$ and an error distribution $\chi$ on small integers. An **LWE sample** for a secret $s \in \mathbb{Z}_q^n$ is a pair $(a, b)$ with $a$ uniform in $\mathbb{Z}_q^n$, $e \leftarrow \chi$ and $b = \langle a, s \rangle + e \bmod q$. Stacking $m$ samples gives a uniform matrix $A \in \mathbb{Z}_q^{m \times n}$ and $b = As + e \bmod q$.
> - **Search-LWE:** recover $s$ from $(A, b)$.
> - **Decision-LWE:** from $(A, b)$, tell the case $b = As + e$ apart from the case where $b$ is uniform in $\mathbb{Z}_q^m$ and independent of $A$.
>
> The **LWE assumption** for $(n, q, \chi, m)$ states that every efficient algorithm has at most negligible advantage at decision-LWE.

The two versions are equally hard. A solver for search gives a solver for decision at once: find a candidate $s$ and check whether $b - As$ is small. Regev proved the reverse direction in 2005 for a prime $q$ of polynomial size, and it matters because security proofs use the decision form. Encryption must produce output that looks random, and decision-LWE is exactly the statement that $As + e$ looks random.

The secret does not have to be uniform. In **small-secret** (normal-form) LWE the secret is drawn from $\chi$ as well, and Applebaum, Cash, Peikert and Sahai showed in 2009 that this is no easier; ML-KEM uses small secrets.

The error distribution is a balance. If $\chi$ always returned 0, the problem would be the easy one of the previous section. If $\chi$ were uniform on $\mathbb{Z}_q$, then $b$ would be uniform whatever $s$ is: the problem would be impossible, and also useless, because the person holding $s$ could not remove the noise either. Useful choices lie between these two extremes.

> [!DEEPER] Going deeper
> **From decision back to search.** Suppose a distinguisher tells LWE samples from uniform ones. To learn $s_1$, guess a value $g$; for each sample, pick a fresh random $t \in \mathbb{Z}_q$ and replace $(a, b)$ by $(a + t \cdot \mathbf{e}_1,\ b + t g)$, where $\mathbf{e}_1$ is the first unit vector. If $g = s_1$, the new pairs are again LWE samples for the same secret; if $g \ne s_1$, the term $t(g - s_1)$ is uniform and so is the new $b$. The distinguisher tells which, so at most $q$ guesses fix $s_1$, and the same is done for each coordinate. This is why $q$ must be of polynomial size.
>
> **Notation in papers.** $\mathrm{LWE}_{n,q,\chi}$ or $\mathrm{LWE}_{n,m,q,\chi}$ name the problem; $\mathrm{LWE}_{n,q,\alpha}$ means Gaussian error of width $\alpha q$. $D_{\mathbb{Z},\sigma}$ is the discrete Gaussian, which gives an integer $x$ probability proportional to $e^{-x^2/2\sigma^2}$. $A_{s,\chi}$ is the distribution of one sample $(a, \langle a, s\rangle + e)$. $[x]_q$ is the centred residue of $x$ in $(-q/2, q/2]$, and $x \leftarrow \chi$ means "sample $x$ from $\chi$".

<Quiz id="q2" />

## Regev's encryption scheme {#regev-encryption}

In 2005 Regev showed how to encrypt with LWE. His idea was to publish LWE samples and call them the key. Anyone can combine samples into a new one whose secret part the owner of $s$ can remove, and the noise then hides a message that sits at a known distance from 0.

> [!DEFINITION] Regev's scheme
> Parameters $n$, $q$, $\chi$ and $m$; the message is one bit $\mu \in \{0, 1\}$.
> - **KeyGen:** pick $s \leftarrow \mathbb{Z}_q^n$, $A \leftarrow \mathbb{Z}_q^{m \times n}$ and $e \leftarrow \chi^m$; set $b = As + e \bmod q$. Publish $(A, b)$ as the public key and keep $s$ private.
> - **Enc:** pick $r \leftarrow \{0,1\}^m$, a random subset of the rows; output $u = A^{T} r \bmod q$ and $v = \langle r, b \rangle + \mu \lfloor q/2 \rfloor \bmod q$.
> - **Dec:** compute $d = v - \langle u, s \rangle \bmod q$, centred into $(-q/2, q/2]$; output 0 if $|d| < q/4$ and 1 otherwise.

![Three stacked boxes. KeyGen, run by the receiver, picks s, A and e and publishes b = As + e. An arrow labelled public key (A, b) leads to Enc, where the sender picks a random subset r of the rows and computes u and v. An arrow labelled ciphertext (u, v) leads to Dec, which computes d, the noise plus the message. A dashed path on the right carries the secret key s from KeyGen to Dec without leaving the receiver.](figures/regev-flow.svg)

*Figure 2. Regev's scheme: the public key travels to the sender, the ciphertext back to the receiver, and the secret key never moves.*

Decryption works because the $As$ part cancels. Since $\langle A^{T} r, s \rangle = \langle r, As \rangle$,

$$
\begin{aligned}
d &= \langle r, As + e \rangle + \mu \lfloor q/2 \rfloor - \langle r, As \rangle \\
  &= \langle r, e \rangle + \mu \lfloor q/2 \rfloor \pmod q .
\end{aligned}
$$

The term $\langle r, e \rangle = \sum_{r_i = 1} e_i$ is the sum of the errors in the chosen rows. Picture $\mathbb{Z}_q$ as a circle: a 0 lands near the top, at 0, and a 1 lands near the bottom, at $q/2$, each pushed aside by that subset sum. If every $|e_i| \le B$, then $|\langle r, e \rangle| \le mB$, and decryption is always correct when

$$
mB < \frac{q}{4} - 1 .
$$

The extra 1 is needed for odd $q$, where $\lfloor q/2 \rfloor = (q-1)/2$ falls a little short of $q/2$; for even $q$, $mB < q/4$ suffices.

![The 23 residues on a circle with 0 at the top. The arc from minus 5 to 5 is shaded blue and decodes to 0; the rest, around q/2 at the bottom, is shaded orange and decodes to 1. A red dot at d = 3 lies in the blue arc and a red dot at d = minus 9 lies in the orange arc.](figures/decode-circle.svg)

*Figure 3. Decoding modulo 23: values within q/4 = 5.75 of 0 decode to 0, the rest to 1.*

### A toy key by hand {#toy-run}

Take $n = 4$, $q = 23$, $m = 7$ and $s = (5, 12, 3, 19)$. The rows of $A$ and the errors are

$$
\begin{aligned}
&(3,17,9,21),\ (14,2,20,6),\ (8,11,1,15),\\
&(19,5,12,4),\ (10,22,7,13),\ (2,16,18,9),\\
&(21,6,3,11),\\
&e = (1, -1, 0, 1, 0, -1, 1) .
\end{aligned}
$$

The first entry of $As$ is $15 + 204 + 27 + 399 = 645 = 28 \cdot 23 + 1$, so it is 1, and adding $e_1 = 1$ gives $b_1 = 2$. All seven entries give $b = (2, 14, 0, 15, 7, 12, 5)$.

To encrypt $\mu = 1$, the sender picks rows 1, 3, 4 and 7, that is $r = (1, 0, 1, 1, 0, 0, 1)$. Then $u$ is the sum of those rows, $(51, 39, 25, 51) \equiv (5, 16, 2, 5)$, and $v = (2 + 0 + 15 + 5) + 11 = 33 \equiv 10$. The receiver computes $\langle u, s \rangle = 25 + 192 + 6 + 95 = 318 = 13 \cdot 23 + 19$, so $d = 10 - 19 = -9$. Since $9 > 5.75$, the bit is 1. As a check, $\langle r, e \rangle = 1 + 0 + 1 + 1 = 3$ and $3 + 11 = 14 \equiv -9$. With the same $r$ and $\mu = 0$, $v = 22$ and $d = 22 - 19 = 3$, which decodes to 0.

These toy parameters break the correctness condition: $mB = 7$, while $q/4 - 1 = 4.75$. This particular key still never fails, because its errors are three $+1$ and two $-1$, so $|\langle r, e \rangle| \le 3$ for every subset. With all seven errors equal to $+1$ and $r$ selecting all rows, $\langle r, e \rangle = 7$ and an encrypted 0 decrypts as 1. The program, a toy for learning (real systems use a vetted implementation of a standard such as ML-KEM), repeats the hand calculation and then tries all $2^7$ subsets for both bits.

```python title="regev_toy.py"
# Regev's encryption with the chapter's toy key: n = 4, q = 23, m = 7. A toy for learning only.
from itertools import product

q = 23
s = [5, 12, 3, 19]
A = [[3, 17, 9, 21], [14, 2, 20, 6], [8, 11, 1, 15], [19, 5, 12, 4],
     [10, 22, 7, 13], [2, 16, 18, 9], [21, 6, 3, 11]]


def keygen(e):
    return [(sum(a * x for a, x in zip(row, s)) + ei) % q for row, ei in zip(A, e)]


def enc(b, r, mu):
    u = [sum(ri * row[j] for ri, row in zip(r, A)) % q for j in range(len(s))]
    return u, (sum(ri * bi for ri, bi in zip(r, b)) + mu * (q // 2)) % q


def dec(u, v):
    d = (v - sum(x * y for x, y in zip(u, s))) % q
    d = d - q if d > q // 2 else d                   # centre into (-q/2, q/2]
    return d, 0 if abs(d) < q / 4 else 1


b = keygen([1, -1, 0, 1, 0, -1, 1])
r = [1, 0, 1, 1, 0, 0, 1]
print("public b:", b)
print("Enc(1) =", enc(b, r, 1), " Dec gives (d, bit) =", dec(*enc(b, r, 1)))
print("Enc(0) =", enc(b, r, 0), " Dec gives (d, bit) =", dec(*enc(b, r, 0)))
for e in ([1, -1, 0, 1, 0, -1, 1], [1] * 7):
    b = keygen(e)
    bad = sum(dec(*enc(b, r, mu))[1] != mu for r in product((0, 1), repeat=7) for mu in (0, 1))
    print("errors", e, ":", bad, "of 256 decryptions wrong")
```

```text id="regev-out"
public b: [2, 14, 0, 15, 7, 12, 5]
Enc(1) = ([5, 16, 2, 5], 10)  Dec gives (d, bit) = (-9, 1)
Enc(0) = ([5, 16, 2, 5], 22)  Dec gives (d, bit) = (3, 0)
errors [1, -1, 0, 1, 0, -1, 1] : 0 of 256 decryptions wrong
errors [1, 1, 1, 1, 1, 1, 1] : 9 of 256 decryptions wrong
```

With the unlucky all-ones key, 9 of the 256 encryptions decrypt wrongly. Real parameters are chosen so that a failure is astronomically rare.

Two more facts about the scheme. Each ciphertext carries a single bit, which is expensive, and the [parameter section](#parameters) returns to that cost. And a common worry, that $b$ is "almost $As$" and therefore leaks $s$, is unfounded: recovering $s$ from $(A, b)$ is exactly search-LWE.

<Quiz id="q3" />

## Security as a sequence of games {#security-proof}

The goal is a theorem of the form "if decision-LWE is hard, the scheme is IND-CPA secure". Recall the [IND-CPA game](/indistinguishability-and-unforgeability#ind-cpa). The adversary $\mathcal{A}$ sees the public key and picks $\mu_0, \mu_1$. The challenger flips a secret coin $\beta$ and returns an encryption of $\mu_\beta$, and $\mathcal{A}$ answers with $\beta'$. The advantage $|\Pr[\beta' = \beta] - \tfrac{1}{2}|$ compares this with the [baseline](/security-games#baselines) of a coin toss.

The proof is a [hybrid argument](/probability-for-cryptographers#hybrids): a chain of games that starts with the real one and ends with one in which the adversary has no information, where consecutive games differ in one respect. Write $S_i$ for the event $\beta' = \beta$ in Game $i$.

- **Game 0** is the real IND-CPA game.
- **Game 1** is the same, except that $b$ in the public key is uniform in $\mathbb{Z}_q^m$. The ciphertext is still computed by the formula.
- **Game 2** replaces the ciphertext by $(u', v' + \mu_\beta \lfloor q/2 \rfloor)$, with $(u', v')$ uniform.

**From Game 0 to Game 1, by decision-LWE.** Build a distinguisher $\mathcal{B}$ from $\mathcal{A}$. It receives a challenge $(A, b)$, hands it to $\mathcal{A}$ as the public key, encrypts $\mu_\beta$ with the public formula (which needs no $s$), and outputs 1 if $\mathcal{A}$ guesses $\beta$. If $b = As + e$, $\mathcal{A}$ is playing Game 0 exactly; if $b$ is uniform, it is playing Game 1 exactly. Hence $|\Pr[S_0] - \Pr[S_1]| \le \mathrm{Adv}^{\mathrm{LWE}}(\mathcal{B})$, and $\mathcal{B}$ runs in about the time of $\mathcal{A}$. The reduction never looks inside $\mathcal{A}$; it only runs it in a simulated game, and it can simulate because encryption needs nothing beyond the public key.

**From Game 1 to Game 2, by the leftover hash lemma.** In Game 1 the matrix $A' = [A \mid b]$, with $m$ rows and $n + 1$ columns, is uniform, and $(u, \langle r, b \rangle) = A'^{T} r$ is the sum of a random subset of its rows. The leftover hash lemma of Impagliazzo, Levin and Luby (1989) says that if

$$
m \ge (n + 1) \log_2 q + 2\lambda ,
$$

this subset sum is within statistical distance $2^{-\lambda}$ of uniform. The intuition is counting: a random linear map sends $2^m$ subsets onto $q^{n+1}$ possible outputs, and when $2^m$ is much larger, every output has about $2^m / q^{n+1}$ preimages, so no output is favoured. The bound is

$$
|\Pr[S_1] - \Pr[S_2]| \le \varepsilon_{\mathrm{LHL}} \le \tfrac{1}{2}\sqrt{q^{n+1} / 2^m} ,
$$

and it holds for every adversary, however powerful. The toy key fails this badly: with $n = 4$ and $q = 23$ the lemma asks for $m \ge 5 \log_2 23 + 2\lambda \approx 22.6 + 2\lambda$, and the toy has $m = 7$.

**Game 2 reveals nothing.** A uniform value shifted by a fixed amount is still uniform, so $v' + \mu_\beta \lfloor q/2 \rfloor$ is uniform whatever $\beta$ is, and $\Pr[S_2] = \tfrac{1}{2}$ exactly. The triangle inequality over the three steps gives

$$
\mathrm{Adv}^{\mathrm{IND\text{-}CPA}}(\mathcal{A}) \le \mathrm{Adv}^{\mathrm{LWE}}(\mathcal{B}) + \varepsilon_{\mathrm{LHL}} + 0 .
$$

> [!THEOREM] Regev, 2005
> If decision-LWE with parameters $(n, q, \chi, m)$ is hard and $m \ge (n+1)\log_2 q + 2\lambda$, then Regev's scheme is IND-CPA secure.

The theorem does not say the scheme cannot be broken. It says that any attack on the scheme converts into an attack on LWE of nearly the same cost, so breaking the scheme is no easier than LWE. The conversion is [tight](/reduction-proofs#tightness): the LWE advantage enters with coefficient 1. Other proofs often give away a multiplicative factor, for instance the number of oracle queries, or end with a square root, and each such loss has to be paid for with larger parameters.

The proof also shows why $r$ must be fresh for every encryption. If the same $r$ encrypts two bits, the two $u$ are equal and $v_1 - v_2 = (\mu_1 - \mu_2)\lfloor q/2 \rfloor$ exactly, with no noise, so anyone sees whether the bits differ. The leftover hash lemma needs $r$ uniform and unused.

<Quiz id="q4" />

## Three requirements pulling on the noise {#parameters}

Choosing parameters means satisfying three requirements that pull in different directions.

1. **Correctness wants small noise.** The worst-case condition is $mB < q/4 - 1$. With Gaussian errors of standard deviation $\sigma$, each $e_i$ enters $\langle r, e\rangle$ with probability one half, so the subset sum has standard deviation about $\sigma\sqrt{m/2}$, and the failure probability is the chance that it exceeds $q/4$.
2. **Security wants noise that is large relative to $q$.** Attacks get easier as $\sigma/q$ shrinks, and Regev's worst-case reduction needs $\sigma$ of at least about $\sqrt{n}$ (precisely, Gaussian width $\alpha q > 2\sqrt{n}$).
3. **Efficiency wants small $n$, $m$ and $\log q$.** The public key holds $mn$ entries of $\log_2 q$ bits each. With $n = 512$, $q = 3329$ and $\lambda = 128$, the leftover hash lemma asks for $m \ge 6259$, and $A$ alone, at 12 bits per entry, takes about 4.8 megabytes, all to encrypt one bit per ciphertext.

The program below measures the first requirement directly. It keeps $n = 32$, $m = 256$ and $q = 3329$, so $q/4 \approx 832$, encrypts 4000 random bits for each noise level, and counts wrong decryptions next to the Gaussian estimate.

<details><summary>Full program</summary>

```python title="failures.py"
# Wrong decryptions in Regev's scheme as the noise grows (n = 32, m = 256, q = 3329).
import numpy as np
from math import erfc, sqrt

q, n, m, trials = 3329, 32, 256, 4000
rng = np.random.default_rng(2026)                 # fixed seed, so every run prints the same lines
A = rng.integers(0, q, (m, n))
s = rng.integers(0, q, n)
for sigma in (10, 30, 50, 90, 400):
    e = np.rint(rng.normal(0, sigma, (trials, m))).astype(np.int64)   # fresh errors per key
    b = (A @ s + e) % q
    r = rng.integers(0, 2, (trials, m))
    mu = rng.integers(0, 2, trials)
    u = r @ A % q
    v = ((r * b).sum(axis=1) + mu * (q // 2)) % q
    d = (v - u @ s) % q
    d = np.where(d > q // 2, d - q, d)            # centre into (-q/2, q/2]
    wrong = np.count_nonzero((np.abs(d) >= q / 4) != mu)
    spread = sigma * sqrt(m / 2)                  # standard deviation of <r, e>
    expect = trials * erfc(q / 4 / spread / sqrt(2))
    print(f"sigma {sigma:3d}: spread {spread:6.1f}, wrong {wrong:4d} of {trials}, expected {expect:6.1f}")
```

</details>

```text id="failures-out"
sigma  10: spread  113.1, wrong    0 of 4000, expected    0.0
sigma  30: spread  339.4, wrong   55 of 4000, expected   56.8
sigma  50: spread  565.7, wrong  555 of 4000, expected  564.9
sigma  90: spread 1018.2, wrong 1566 of 4000, expected 1654.9
sigma 400: spread 4525.5, wrong 1991 of 4000, expected 3416.4
```

While the spread is well below $q/4$, the estimate matches the count. Once the spread passes $q/4$, the noise wraps around the circle, the estimate (which ignores wraparound) overshoots, and at $\sigma = 400$ about half the bits are wrong, as good as guessing. Since security pushes $\sigma$ up, correctness pushes it down, and efficiency limits $m$, $n$ and $q$, the noise cannot simply be made as small or as large as possible.

Between Regev's paper in 2005 and the ML-KEM standard in 2024, four ideas relieved the efficiency problem: encrypting many bits at once by making $s$ a matrix, small secrets, compressing ciphertexts by dropping low-order bits, and replacing the random matrix by a structured one. The last idea is the subject of the next two sections.

## Ring-LWE: from vectors to polynomials {#ring-lwe}

A random $m \times n$ matrix costs $mn$ numbers to store and $mn$ multiplications to apply. A matrix with a special shape, determined by only $n$ numbers, shrinks the key by a factor of $n$, and if it can be applied with a fast transform, multiplication drops to about $n \log n$ operations. Polynomials supply such matrices.

> [!DEFINITION] The polynomial ring
> For $n$ a power of two, $R_q = \mathbb{Z}_q[x]/(x^n + 1)$ is the set of polynomials of degree below $n$ with coefficients in $\mathbb{Z}_q$. Elements add coefficient by coefficient; they multiply as polynomials, after which every $x^n$ is replaced by $-1$. An element is stored as its coefficient vector in $\mathbb{Z}_q^n$.

Take $n = 4$, $q = 17$, $a = 1 + 2x + 3x^2 + 4x^3$ and $b = 5 + 6x + 7x^2 + 8x^3$. The ordinary product is $5 + 16x + 34x^2 + 60x^3 + 61x^4 + 52x^5 + 32x^6$. Folding with $x^4 = -1$, $x^5 = -x$ and $x^6 = -x^2$ gives

$$
\begin{aligned}
&(5 - 61) + (16 - 52)x + (34 - 32)x^2 + 60x^3 \\
&= -56 - 36x + 2x^2 + 60x^3 \\
&\equiv 12 + 15x + 2x^2 + 9x^3 \pmod{17} .
\end{aligned}
$$

![Top row: the seven coefficients 5, 16, 34, 60, 61, 52, 32 of the ordinary product, for x to the powers 0 to 6. Black arrows take the first four straight down; red dashed arrows take the coefficients of x to the 4, 5 and 6 back to the boxes of x to the 0, 1 and 2 with a minus sign. The sums are minus 56, minus 36, 2 and 60, which reduce to 12, 15, 2 and 9 mod 17.](figures/negacyclic-fold.svg)

*Figure 4. Reducing modulo x^4 + 1: the high coefficients fold back with a sign change.*

Multiplying by $x$ moves every coefficient to the next power. The top coefficient has nowhere to go, so it reappears as the constant term, negated. Multiplication by a fixed $a$ is therefore linear in the coefficients of $b$, so it has a matrix. Its columns are the coefficients of $a$, $xa$, $x^2a$ and $x^3a$; every column repeats the one before it moved down a row, and the entry that wraps round to the top changes sign. Such a matrix is called **negacyclic**:

$$
\begin{pmatrix} 1 & -4 & -3 & -2 \\ 2 & 1 & -4 & -3 \\ 3 & 2 & 1 & -4 \\ 4 & 3 & 2 & 1 \end{pmatrix}
\begin{pmatrix} 5 \\ 6 \\ 7 \\ 8 \end{pmatrix}
=
\begin{pmatrix} -56 \\ -36 \\ 2 \\ 60 \end{pmatrix} .
$$

Although it holds $n^2$ numbers, the first column determines all of them. Reducing modulo $x^n - 1$ instead would give a cyclic matrix with no sign changes; the minus sign is what $x^n + 1$ contributes.

> [!DEFINITION] Ring-LWE
> A **Ring-LWE sample** is $(a, b = a \cdot s + e)$ with $a$ uniform in $R_q$, a secret $s \in R_q$ and an error $e \in R_q$ whose coefficients are drawn from $\chi$. Search and decision are defined as for LWE.

Written out, one Ring-LWE sample is $n$ LWE-style equations that share one negacyclic matrix.

**Speed.** Multiplication becomes cheap through the number-theoretic transform (NTT), a Fourier transform whose arithmetic is done modulo $q$. The NTT evaluates a polynomial at every root of $x^n + 1$. These roots are $\psi, \psi^3, \psi^5, \dots$ for an element $\psi$ of order $2n$, and such a $\psi$ exists when $q \equiv 1 \pmod{2n}$. At each root, multiplying two polynomials just multiplies their values. A multiplication therefore takes two transforms of $O(n \log n)$ steps, $n$ multiplications of values, and a transform back. With $n = 256$ the total is a few thousand operations, compared with $256^2 = 65{,}536$ for the schoolbook method. In the example, $17 \equiv 1 \pmod 8$ and $\psi = 2$ works, since $2^4 = 16 \equiv -1$. The program multiplies $a$ and $b$ all three ways.

<details><summary>Full program</summary>

```python title="negacyclic.py"
# Multiplying in Z_17[x]/(x^4 + 1) three ways: fold, matrix, and evaluation at the roots of x^4 + 1.
q, n = 17, 4
a, b = [1, 2, 3, 4], [5, 6, 7, 8]                  # 1 + 2x + 3x^2 + 4x^3 and 5 + 6x + 7x^2 + 8x^3

full = [sum(a[i] * b[k - i] for i in range(n) if 0 <= k - i < n) for k in range(2 * n - 1)]
fold = [full[k] - (full[k + n] if k + n < 2 * n - 1 else 0) for k in range(n)]   # x^4 = -1
print("ordinary product:", full)
print("folded:", fold, " mod 17:", [c % q for c in fold])

M = [[a[i - j] if i >= j else -a[n + i - j] for j in range(n)] for i in range(n)]
print("matrix of a:", M)
print("matrix times b:", [sum(x * y for x, y in zip(row, b)) for row in M])

psi = 2                                            # 2^4 = 16 = -1 mod 17: a primitive 8th root of 1
roots = [pow(psi, 2 * k + 1, q) for k in range(n)]
at = lambda p, w: sum(c * pow(w, i, q) for i, c in enumerate(p)) % q
pointwise = [at(a, w) * at(b, w) % q for w in roots]
back = [pow(n, -1, q) * sum(p * pow(w, -i, q) for p, w in zip(pointwise, roots)) % q for i in range(n)]
print("roots:", roots, " pointwise products:", pointwise, " back:", back)
print("3329 - 1 = 2^8 * 13:", 3328 == 2 ** 8 * 13)
```

</details>

```text id="negacyclic-out"
ordinary product: [5, 16, 34, 60, 61, 52, 32]
folded: [-56, -36, 2, 60]  mod 17: [12, 15, 2, 9]
matrix of a: [[1, -4, -3, -2], [2, 1, -4, -3], [3, 2, 1, -4], [4, 3, 2, 1]]
matrix times b: [-56, -36, 2, 60]
roots: [2, 8, 15, 9]  pointwise products: [3, 6, 3, 2]  back: [12, 15, 2, 9]
3329 - 1 = 2^8 * 13: True
```

The last line concerns ML-KEM's modulus $q = 3329$. Since $3328 = 2^8 \cdot 13$, it has a primitive 256-th root of unity but no 512-th, so for $n = 256$ its NTT stops one level short of the full transform; the [next chapter](/from-regev-to-ml-kem#ntt) shows how that works.

**How secure is the structure?** Lyubashevsky, Peikert and Regev (2010) proved that Ring-LWE is as hard as worst-case problems on ideal lattices, a narrower class than all lattices. Structure could help an attacker, and the evidence for Ring-LWE is of a different kind from that for unstructured LWE. Through 2025, the known structural attacks worked only in rings other than the rings $\mathbb{Z}_q[x]/(x^n + 1)$ with $n$ a power of two that practice uses. In November 2026 a preprint from Anthropic gave a quantum algorithm that solves random Ring-LWE and low-rank Module-LWE instances over these rings, for suitable moduli, in quasi-polynomial time: slower than any polynomial but faster than any exponential, like $n^{\log n}$. The authors call it galactic, meaning far too slow for any deployed parameters, ML-KEM and ML-DSA included. The standards remain safe from it. What it does show is that the algebra of these rings gives an attacker something to work with.

<Quiz id="q5" />

## Module-LWE, the middle ground {#module-lwe}

Plain LWE has the best security evidence and large keys; Ring-LWE has small keys and more structure. Module-LWE sits between them.

> [!DEFINITION] Module-LWE
> A **Module-LWE sample** with secret $s \in R_q^k$ is $(a, b = \langle a, s \rangle + e)$, with $a$ uniform in $R_q^k$ and a small error $e \in R_q$. With $k$ samples, $A \in R_q^{k \times k}$ and $b = As + e$.

With $k = 1$ Module-LWE reduces to Ring-LWE, and with $n = 1$ to ordinary LWE with $k$ unknowns. ML-KEM fixes the ring at $n = 256$ and $q = 3329$ and uses $k \in \{2, 3, 4\}$, so its LWE dimension $nk$ is 512, 768 or 1024. The three security levels differ only in $k$, and one implementation of arithmetic on 256-coefficient polynomials serves all of them. The ring dimension $n = 256$ and the LWE dimension $nk$ are easy to confuse; attacks are measured against $nk$.

The matrix $A$ holds $k^2$ ring elements of $n$ coefficients each, and it is never stored or transmitted: both sides expand it from a 32-byte seed with a hash function. The noise comes from the **centred binomial distribution** $\mathsf{CBD}_\eta$: take $2\eta$ uniform bits $a_1, \dots, a_\eta, b_1, \dots, b_\eta$ and output $\sum_{i=1}^{\eta}(a_i - b_i)$. Its values lie in $[-\eta, \eta]$ and its variance is $\eta/2$, so $\eta = 3$ in ML-KEM-512 gives standard deviation $\sqrt{1.5} \approx 1.22$. It replaces a Gaussian because it is easy to sample in constant time, with no tables and no branches that depend on secrets. The [next chapter](/from-regev-to-ml-kem#cbd) treats it in detail.

> [!DEEPER] Going deeper
> Papers write $\mathrm{MLWE}_{k,\eta}$ or $\mathrm{MLWE}_{n,k,q,\eta}$, and $S_\eta$ for the ring elements whose coefficients lie in $[-\eta, \eta]$. The Kyber security theorem has the form
>
> $$
> \mathrm{Adv}^{\mathrm{cpa}}(\mathcal{A}) \le 2\,\mathrm{Adv}^{\mathrm{mlwe}}_{k+1,k,\eta}(\mathcal{B}).
> $$
>
> The subscript $k+1, k$ means an instance with $k+1$ samples and rank $k$: the ciphertext $(u, v)$ is one Module-LWE instance for the matrix $A^{T}$ extended by one more row, the public key. The factor 2 comes from two game hops that each use the assumption, one for the public key and one for the ciphertext; Kyber's small $r$ makes the second hop a Module-LWE step where Regev's scheme used the leftover hash lemma.

<Quiz id="q6" />

## SIS, the dual problem, and NTRU {#sis-ntru}

Two more problems complete the family. The first is the mirror image of LWE.

> [!DEFINITION] Short integer solution (SIS)
> Given a uniform $A \in \mathbb{Z}_q^{n \times m}$ with $m > n$, find a nonzero $z \in \mathbb{Z}^m$ with $Az \equiv 0 \pmod q$ and $\|z\| \le \beta$, where $\beta$ is much smaller than $q$. **Module-SIS** is the same over $R_q^k$.

Finding some solution is easy: linear algebra gives all $q^{m-n}$ of them modulo $q$. The difficulty lies entirely in finding a short one. In lattice terms, the solutions form the lattice $L^\perp = \{z \in \mathbb{Z}^m : Az \equiv 0\}$, and SIS asks for a short vector in it, an instance of approximate SVP. LWE with the matrix $A^{T}$, that is $b = A^{T}s + e$, asks for the lattice point closest to $b$ in $L = \{y : y \equiv A^{T}x \bmod q \text{ for some } x\}$, a bounded-distance decoding problem. After scaling by $q$, each of the two lattices is the dual of the other, and for that reason SIS and LWE are known as dual problems. The duality also gives attackers two routes against an LWE scheme: the **primal** attack solves the decoding problem directly, and the **dual** attack finds short vectors in the dual lattice and uses them as distinguishers.

Ajtai proved in 1996, nine years before Regev's paper, that an algorithm for random SIS instances would also solve lattice problems in the worst case; lattice cryptography began with that result. SIS is the basis of lattice signatures such as ML-DSA.

NTRU is older than both standards and has a different shape. Hoffstein, Pipher and Silverman presented it informally at CRYPTO in 1996, during the rump session, and the full paper appeared in 1998. It was the earliest lattice scheme efficient enough for real use. The secret is two small polynomials $f, g \in R_q$, and the public key is $h = g \cdot f^{-1}$, which looks uniform. The pairs $(u, v)$ with $v = h \cdot u$ in $R_q$ form the **NTRU lattice**, and $(f, g)$ is in it because $h \cdot f = g$. That vector is unusually short for the lattice, so recovering the key is a unique-SVP problem. No reduction from worst-case problems is known for NTRU. Even so, nobody has broken it since 1996, and FN-DSA (Falcon) is built on NTRU lattices, where an extended secret $(f, g, F, G)$ serves as the good basis that lets the signer sample short vectors.

<Quiz id="q7" />

## Estimating the cost of an attack {#attacks}

ML-KEM-512 is said to offer about 118 bits of security. That number does not come from Regev's reduction, which is qualitative. It comes from the Kyber specification (version 3.02, 2021), which costs the best known attacks in a model called **core-SVP**, following the method of Albrecht, Player and Scott (2015). This section reproduces the main calculation.

**The primal attack** turns LWE into a short-vector problem with Kannan's embedding. Given $b = As + e$, form the lattice

$$
\begin{aligned}
\Lambda = \{(x, y, z) &\in \mathbb{Z}^n \times \mathbb{Z}^m \times \mathbb{Z} :\\
Ax - y + zb &\equiv 0 \pmod q\} ,
\end{aligned}
$$

of dimension $d = n + m + 1$ and determinant $q^m$. Choosing $x = s$ and $z = -1$ forces $y = -e$, so the planted vector $(s, -e, -1)$ lies in $\Lambda$. When $s$ is also short, which is ML-KEM's case, this vector has length about $\sigma\sqrt{n + m}$. A typical shortest vector of a random lattice with these parameters has length about $\sqrt{d / 2\pi e}\, q^{m/d}$ by the Gaussian heuristic, which is much larger. For ML-KEM-512, with $n = m = 512$ and $\sigma = \sqrt{1.5}$, the planted vector has length about 39 against about 445 for a typical one. The planted vector is unusually short, and [BKZ](/lattices) with a large enough block size $\beta$ finds it.

BKZ-$\beta$ succeeds once the part of the planted vector that lies in the span of the final $\beta$ Gram-Schmidt vectors is shorter than the Gram-Schmidt vector at the start of that last block (Alkim, Ducas, Pöppelmann and Schwabe, 2016). With $\delta(\beta)$ the root-Hermite factor BKZ-$\beta$ achieves, the condition becomes

$$
\sigma \sqrt{\beta} \le \delta(\beta)^{2\beta - d - 1}\, q^{m/d} .
$$

The attacker also chooses $m$: more samples raise $q^{m/d}$ but also raise $d$. The **core-SVP** model then charges the whole of BKZ as one call to an SVP solver in dimension $\beta$, costing $2^{0.292\beta}$ classically and $2^{0.265\beta}$ on a quantum computer.

> [!DEEPER] Going deeper
> **Where the condition comes from.** The geometric series assumption models a BKZ-reduced basis as having Gram-Schmidt lengths $\|b_i^*\| \approx \delta^{d - 2i + 1} (\det\Lambda)^{1/d}$, a straight line on a log scale. The last block starts at $i = d - \beta + 1$, where this gives $\delta^{2\beta - d - 1} q^{m/d}$. A vector of length $\ell \approx \sigma\sqrt{d}$ in a random direction has a projection onto $\beta$ of the $d$ directions of length about $\ell\sqrt{\beta/d} = \sigma\sqrt{\beta}$. When that projection is the shorter of the two, the SVP call on the last block finds it, and the later steps of BKZ lift it to the full planted vector.
>
> **Why the bit count is not Regev's theorem.** Regev's reduction (STOC 2005; *Journal of the ACM* 56(6), 2009) shows that whoever solves decision-LWE quickly, for Gaussian width $\alpha q > 2\sqrt{n}$, could with a quantum computer also approximate $\mathrm{GapSVP}_{\tilde{O}(n/\alpha)}$ quickly on any lattice of dimension $n$. LWE therefore rests on worst-case hardness, but the reduction is loose: parameters it would certify are much larger than deployed ones, so practical schemes take their parameters from attack estimates.

For ML-KEM-512, $nk = 512$, $q = 3329$, and both secret and error come from $\mathsf{CBD}_3$, so $\sigma = \sqrt{3/2}$. With $m = 512$, the lattice has $d = 1025$ and $q^{m/d} \approx 57.5$. The program scans $\beta$ and then lets the attacker optimise $m$ for several dimensions.

<details><summary>Full program</summary>

```python title="primal.py"
# Core-SVP estimate of the primal attack on LWE, using the success condition of the chapter.
from math import e, pi, sqrt


def delta(beta):                                  # root-Hermite factor reached by BKZ-beta
    return (beta / (2 * pi * e) * (pi * beta) ** (1 / beta)) ** (1 / (2 * (beta - 1)))


def sides(beta, n, m, q, sigma):                  # left and right side of the condition
    d = n + m + 1
    return sigma * sqrt(beta), delta(beta) ** (2 * beta - d - 1) * q ** (m / d)


def works(beta, n, m, q, sigma):
    lhs, rhs = sides(beta, n, m, q, sigma)
    return lhs <= rhs


def best_beta(n, q, sigma):                       # the attacker also chooses m, the samples used
    return min(next((b for b in range(60, n + m) if works(b, n, m, q, sigma)), n + m)
               for m in range(n // 2, 2 * n))


if __name__ == "__main__":
    for beta in (380, 400, 405, 406, 410):
        lhs, rhs = sides(beta, 512, 512, 3329, sqrt(1.5))
        print(f"beta {beta}: {lhs:.2f} vs {rhs:.2f}  delta {delta(beta):.6f}  {'holds' if lhs <= rhs else 'fails'}")
    for n in (256, 384, 512, 640, 768, 1024):
        beta = best_beta(n, 3329, sqrt(1.5) if n <= 512 else 1.0)
        print(f"dimension {n:4d}: beta {beta}, classical {0.292 * beta:.0f} bits, quantum {0.265 * beta:.0f} bits")
```

</details>

```text id="primal-out"
beta 380: 23.87 vs 19.22  delta 1.004126  fails
beta 400: 24.49 vs 23.41  delta 1.003982  fails
beta 405: 24.65 vs 24.54  delta 1.003948  fails
beta 406: 24.68 vs 24.77  delta 1.003941  holds
beta 410: 24.80 vs 25.70  delta 1.003914  holds
dimension  256: beta 165, classical 48 bits, quantum 44 bits
dimension  384: beta 283, classical 83 bits, quantum 75 bits
dimension  512: beta 406, classical 119 bits, quantum 108 bits
dimension  640: beta 502, classical 147 bits, quantum 133 bits
dimension  768: beta 624, classical 182 bits, quantum 165 bits
dimension 1024: beta 874, classical 255 bits, quantum 232 bits
```

The smallest successful block size is $\beta = 406$, and letting the attacker vary $m$ does not reduce it. The classical cost is $0.292 \cdot 406 \approx 118.6$ bits and the quantum cost $0.265 \cdot 406 \approx 107.6$ bits, which is the specification's primal estimate: $\beta = 406$ and 118 bits. (Dimensions above 512 use $\sigma = 1$, the noise of the larger ML-KEM sets.)

![A line chart of core-SVP bits against LWE dimension from 256 to 1024. The classical line rises from 48 to 255 bits and the quantum line from 44 to 232 bits, both nearly straight. Dashed red lines mark 128 and 192 bits; dotted verticals mark the three ML-KEM parameter sets.](figures/security-vs-dimension.svg)

*Figure 5. Estimated primal-attack cost grows almost linearly with the LWE dimension.*

The growth is close to linear: about 256 more dimensions buy about 64 more bits. NIST defines its security categories by the computing effort needed to attack AES (category 1 is AES-128 key search, category 3 is AES-192). Core-SVP undercounts what an attacker really pays, since it ignores memory and the many SVP calls inside BKZ, so the 512 and 768 sets can sit slightly below the 128 and 192 marks in Figure 5 and still count as categories 1 and 3.

**Other attacks.** The dual attack finds a short $w$ with $A^{T}w \equiv 0$; then $\langle w, b \rangle = \langle w, e \rangle$ is small for real LWE samples and uniform otherwise, and it costs about as much as the primal route. Hybrid attacks combine lattice reduction with guessing some secret entries, which helps when the secret is sparse or ternary. BKW and the algebraic Arora-Ge attack need more samples than any scheme publishes. The **lattice estimator**, a free Sage program maintained by Albrecht and co-authors, implements the primal condition with its refinements and every known attack, and reports the cheapest. Papers cite it together with a commit hash, and a referee normally starts by rerunning it at that commit.

<Quiz id="q8" />

## A last exercise: one bit, guaranteed {#exercise}

A designer wants a Regev key with $q = 3329$, errors in $\{-1, 0, 1\}$, and decryption that can never fail. How many samples $m$ can the key have at most? With $\lambda = 128$, how large can $n$ be if the leftover hash lemma must still apply? What does the answer say about the parameter tension?

> [!SOLUTION] Show solution
> 1. Guaranteed correctness needs $mB < q/4 - 1$ with $B = 1$, so $m < 3329/4 - 1 = 831.25$, and $m \le 831$.
> 2. The leftover hash lemma needs $m \ge (n + 1)\log_2 q + 2\lambda$. With $m = 831$ and $\log_2 3329 \approx 11.70$:
>
>    $$
>    \begin{aligned}
>    n + 1 &\le \frac{831 - 256}{11.70} \approx 49.1,\\
>    n &\le 48 .
>    \end{aligned}
>    $$
>
> 3. An LWE dimension of 48 is far below the smallest dimension in Figure 5, 256, which is already rated at only 48 bits classically (far under the 128-bit level), so this key would be broken quickly. Worst-case correctness and the leftover hash lemma together leave no room for security, which is why real schemes accept a tiny failure probability, use small secrets and compression, and replace the leftover hash lemma by a second LWE assumption.

The [next chapter](/from-regev-to-ml-kem) turns Regev's scheme into K-PKE, the encryption scheme inside ML-KEM, one engineering decision at a time.

## Sources {#sources}

- Regev, "On Lattices, Learning with Errors, Random Linear Codes, and Cryptography", STOC 2005; journal version in *Journal of the ACM* 56(6), 2009.
- Applebaum, Cash, Peikert and Sahai, "Fast Cryptographic Primitives and Circular-Secure Encryption Based on Hard Learning Problems", CRYPTO 2009.
- Impagliazzo, Levin and Luby, "Pseudo-random Generation from One-way Functions", STOC 1989.
- Lyubashevsky, Peikert and Regev, "On Ideal Lattices and Learning with Errors over Rings", EUROCRYPT 2010.
- Anthropic, "Galactic Quasi-Polynomial Quantum Algorithms for Integral and Module Lattices", preprint, 2026.
- Ajtai, "Generating Hard Instances of Lattice Problems", STOC 1996.
- Hoffstein, Pipher and Silverman, "NTRU: A Ring-Based Public Key Cryptosystem", ANTS-III, 1998.
- Avanzi et al., "CRYSTALS-Kyber Algorithm Specifications and Supporting Documentation", version 3.02, 2021.
- Albrecht, Player and Scott, "On the Concrete Hardness of Learning with Errors", *Journal of Mathematical Cryptology*, 2015.
- Alkim, Ducas, Pöppelmann and Schwabe, "Post-quantum Key Exchange: A New Hope", USENIX Security 2016.
- NIST FIPS 203, "Module-Lattice-Based Key-Encapsulation Mechanism Standard", 2024.
- NIST, "Submission Requirements and Evaluation Criteria for the Post-Quantum Cryptography Standardization Process", 2016.
- Albrecht et al., the lattice estimator, https://github.com/malb/lattice-estimator.
