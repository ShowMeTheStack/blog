---
title: "SNARKs, PLONK and STARKs"
slug: "snarks-plonk-and-starks"
date: "2026-12-24"
updated: "2026-12-24"
description: "How a short proof can stand for a huge computation: circuits, R1CS and QAPs, pairing-based Groth16, KZG commitments and PLONK's universal setup, Halo 2 and recursion, hash-based STARKs built on FRI, and the systems and toolchains that use them."
tags: [cryptography, zero-knowledge, snarks, r1cs, qap, groth16, kzg, plonk, halo2, starks, fri, zk-rollups]
series: "cryptography"
series_order: 62
teaches: [crypto-snarks, crypto-arithmetic-circuits-r1cs, crypto-qap, crypto-pairing-checks, crypto-groth16, crypto-kzg-commitments, crypto-plonk, crypto-permutation-argument, crypto-halo2-recursion, crypto-air, crypto-fri, crypto-starks, crypto-zk-applications, crypto-zk-toolchains]
mentions: [bls-signatures, crypto-pairings, crypto-trusted-setup, crypto-fiat-shamir, crypto-bulletproofs, crypto-pedersen-commitment, crypto-merkle-trees, crypto-reed-solomon, crypto-schwartz-zippel, crypto-anonymous-credentials, crypto-range-proofs]
prerequisites: [finite-fields, applications-of-hash-functions, pairings-and-bls-signatures, commitments-and-zero-knowledge-proofs, sigma-protocols-and-bulletproofs]
merged_from: []
---

A zero-knowledge rollup executes ten thousand transactions away from the main blockchain and posts the new state with one proof that every transaction was valid. The chain's nodes check that proof in milliseconds instead of executing the transactions again. Such proof systems are called **succinct**: the proof stays small and quick to check however large the computation is. This chapter explains the three families in use: pairing-based SNARKs such as Groth16, PLONK with its universal setup, and STARKs, which need only a hash function.

One idea runs through all three. The computation becomes polynomial equations, the prover commits to the polynomials, and the verifier tests the equations at a few random points. One small statement, $y = x^3 + x + 5$ with $y = 35$, follows every stage, in the field $\mathbb{F}_{97}$ so that each number fits on a line.

**Prerequisites:** [prime fields](/finite-fields#prime-fields), [Merkle trees](/applications-of-hash-functions#merkle-trees), [the Fiat-Shamir transform](/commitments-and-zero-knowledge-proofs#fiat-shamir), [trusted setup](/commitments-and-zero-knowledge-proofs#trusted-setup), [pairings](/pairings-and-bls-signatures) and the inner-product argument of [Bulletproofs](/sigma-protocols-and-bulletproofs).

## What a SNARK promises {#snark-definition}

The sigma protocols and Bulletproofs of the previous chapter prove statements about a handful of commitments. A proof that grows with the circuit, or a verifier that touches every constraint, is far too slow for a node that checks thousands of proofs. The target is one message whose size and verification time are polylogarithmic or constant in the circuit size, checked in milliseconds.

> [!DEFINITION] SNARK
> A succinct non-interactive argument of knowledge for an NP relation $R$ of pairs $(x, w)$, a public statement and a secret witness, has three algorithms:
> - $\mathsf{Setup}(1^\lambda) \to (\mathsf{pk}, \mathsf{vk})$ makes a proving key and a verification key;
> - $\mathsf{Prove}(\mathsf{pk}, x, w) \to \pi$ makes a proof;
> - $\mathsf{Verify}(\mathsf{vk}, x, \pi) \to \{0, 1\}$ accepts or rejects.
>
> It is **complete** (honest proofs of true statements are accepted), **knowledge sound** (from any efficient prover that makes the verifier accept, an extractor obtains a valid $w$) and **succinct** (the size of $\pi$ and the time of $\mathsf{Verify}$ are sublinear in the computation, often polylogarithmic or constant). A **zk-SNARK** is also zero knowledge: a proof reveals nothing about $w$ beyond the statement's truth.

An **argument** is sound only against provers with bounded computing power: someone who breaks the underlying assumption, discrete logarithms or a hash function, could prove false statements. **Of knowledge** is the extractor property of [proofs of knowledge](/commitments-and-zero-knowledge-proofs#proof-of-knowledge). **Non-interactive** means one message, usually obtained with Fiat-Shamir. The savings are paid for elsewhere: the prover works much harder than the computation, and pairing-based systems need a setup. A rollup accepts both, because one prover serves every verifying node.

## Arithmetic circuits and R1CS {#r1cs}

Most SNARK systems first turn the computation into an **arithmetic circuit** over a large prime field $\mathbb{F}_p$, the field version of a circuit of logic gates: every wire carries an element of $\mathbb{F}_p$, and every gate adds or multiplies two wires. The witness is an assignment to all the wires that agrees with every gate and the public inputs. The most widely used intermediate form is the **rank-1 constraint system** (R1CS), which libsnark and circom produce.

> [!DEFINITION] R1CS
> Matrices $A, B, C \in \mathbb{F}^{n \times m}$ define $n$ constraints on $m$ variables. A vector $\mathbf{z} \in \mathbb{F}^m$ satisfies the system when
>
> $$
> (A\mathbf{z}) \circ (B\mathbf{z}) = C\mathbf{z},
> $$
>
> where $\circ$ multiplies entry by entry. By convention $z_1 = 1$, the public inputs come next, and the witness follows.

Row $i$ says that one linear combination of the variables times another equals a third, so each row holds exactly one multiplication. Additions and multiplications by constants are free inside the linear combinations, and $z_1 = 1$ lets a row add constants.

**The running example.** The prover claims to know $x$ with $x^3 + x + 5 = 35$. Flatten the computation into steps with one multiplication each and collect the variables in $\mathbf{z} = (1, x, t, u, y)$. The convention would put the public $y$ right after the 1, as $(1, y, x, t, u)$; the example keeps $y$ last so that the rows read left to right, and the programs follow this order. The rows are $x \cdot x = t$, $t \cdot x = u$ and $1 \cdot (5 + x + u) = y$, with the matrices of Figure 1. The integer solution $x = 3$ gives $\mathbf{z} = (1, 3, 9, 27, 35)$, and the rows read $3 \cdot 3 = 9$, $9 \cdot 3 = 27$ and $1 \cdot 35 = 35$.

![Three matrices A, B and C, each with three rows and five columns labelled 1, x, t, u, y, with their nonzero entries shaded. Below them the vector z = (1, 3, 9, 27, 35) and the three row checks: 3 times 3 equals 9, 9 times 3 equals 27, and 1 times 35 equals 35.](figures/r1cs.svg)

*Figure 1. The R1CS of the running example. Each row picks one product out of $\mathbf{z}$.*

The program checks the rows over $\mathbb{F}_{97}$, rejects a vector with one wrong entry and searches the field for witnesses. Like every program here it is a toy for learning; real systems use a vetted library.

```python title="r1cs.py"
# The R1CS of y = x^3 + x + 5 with y = 35, checked row by row over F_97.
# For learning only; real systems compile circuits with a vetted toolchain.
P = 97
#     1  x  t  u  y              z = (1, x, t, u, y)
A = [[0, 1, 0, 0, 0], [0, 0, 1, 0, 0], [1, 0, 0, 0, 0]]
B = [[0, 1, 0, 0, 0], [0, 1, 0, 0, 0], [5, 1, 0, 1, 0]]
C = [[0, 0, 1, 0, 0], [0, 0, 0, 1, 0], [0, 0, 0, 0, 1]]


def dot(row, z):
    return sum(r * v for r, v in zip(row, z)) % P


def satisfied(z):
    return all(dot(a, z) * dot(b, z) % P == dot(c, z) for a, b, c in zip(A, B, C))


def witness(x):                         # the prover fills in the temporaries
    t = x * x % P
    u = t * x % P
    return [1, x, t, u, (u + x + 5) % P]


if __name__ == "__main__":
    z = witness(3)
    assert z[4] == 3**3 + 3 + 5         # agrees with ordinary integers
    print("z =", z, "satisfied:", satisfied(z))
    for i, (a, b, c) in enumerate(zip(A, B, C), 1):
        print(f"row {i}: {dot(a, z)} * {dot(b, z)} = {dot(c, z)}")
    print("z with u = 28:", satisfied([1, 3, 9, 28, 35]))
    print("all x in F_97 with y = 35:", [x for x in range(P) if witness(x)[4] == 35])
```

```text id="r1cs-out"
z = [1, 3, 9, 27, 35] satisfied: True
row 1: 3 * 3 = 9
row 2: 9 * 3 = 27
row 3: 1 * 35 = 35
z with u = 28: False
all x in F_97 with y = 35: [3, 18, 76]
```

The field has three witnesses, $x = 3$, $18$ and $76$, because arithmetic wraps around modulo 97. A circuit describing integers must therefore rule out wrap-around itself, for instance with range checks. The third row spends a whole constraint on additions; merged into the second as $t \cdot x = y - x - 5$ (a valid row, since $C\mathbf{z}$ may be any linear combination), it disappears.

<Quiz id="q1" />

## From rows to one polynomial: the QAP {#qap}

Checking $n$ rows one by one takes time linear in $n$. Gennaro, Gentry, Parno and Raykova (2013) turned all the rows into one polynomial identity, the **quadratic arithmetic program** (QAP), which a verifier can test at a single random point.

Pick distinct field elements $r_1, \dots, r_n$, one per row. For each variable $j$, let $A_j(X)$ be the polynomial of degree less than $n$ that passes through column $j$ of $A$, so that $A_j(r_i) = A_{i,j}$ (Lagrange interpolation finds it), and define $B_j$ and $C_j$ the same way. Weight the columns with the witness:

$$
\begin{aligned}
A(X) &= \textstyle\sum_j z_j A_j(X),\\
B(X) &= \textstyle\sum_j z_j B_j(X),\\
C(X) &= \textstyle\sum_j z_j C_j(X).
\end{aligned}
$$

At $X = r_i$ these polynomials equal the three linear combinations of row $i$, so row $i$ holds exactly when $A(r_i)B(r_i) - C(r_i) = 0$. With the **target polynomial** $Z(X) = \prod_i (X - r_i)$ this gives the key fact.

> [!THEOREM] QAP satisfiability
> The vector $\mathbf{z}$ satisfies the R1CS if and only if $A(X)B(X) - C(X)$ vanishes at every $r_i$, which happens if and only if $Z(X)$ divides it: there is a polynomial $H(X)$ with
>
> $$
> A(X)B(X) - C(X) = H(X)Z(X).
> $$

Divisibility is what a SNARK proves. The prover computes $H$ and commits to the polynomials, and the verifier tests the identity at one random point $s$. If the prover cheated, $A(X)B(X) - C(X) - H(X)Z(X)$ is a nonzero polynomial of some degree $d$ with at most $d$ roots, so a uniformly random $s$ hits one with probability at most $d/|\mathbb{F}|$. This is the Schwartz-Zippel lemma in one variable; over a field of about $2^{255}$ elements the bound is negligible.

In the example, place the rows at $r = 1, 2, 3$, so $Z(X) = (X - 1)(X - 2)(X - 3)$. For the honest witness, $A(X)$ takes the values 3, 9 and 1 at these points (the left factors of the rows), $B(X)$ takes 3, 3 and 35, and $C(X)$ takes 9, 27 and 35.

<details><summary>Full program: polynomial helpers over the field of 97 elements</summary>

```python title="poly.py"
# Polynomials over the field F_97, stored as coefficient lists, lowest power first.
# A teaching helper; real provers use large fields, FFTs and a vetted library.
P = 97


def trim(a):
    a = [x % P for x in a]
    while a and a[-1] == 0:
        a.pop()
    return a


def add(a, b):
    n = max(len(a), len(b))
    return trim([(a[i] if i < len(a) else 0) + (b[i] if i < len(b) else 0) for i in range(n)])


def scale(a, c):
    return trim([x * c for x in a])


def sub(a, b):
    return add(a, scale(b, -1))


def mul(a, b):
    out = [0] * (len(a) + len(b))
    for i, x in enumerate(a):
        for j, y in enumerate(b):
            out[i + j] += x * y
    return trim(out)


def ev(a, x):                                   # Horner's rule
    r = 0
    for c in reversed(a):
        r = (r * x + c) % P
    return r


def divmod_(a, b):                              # a = q * b + r with deg r < deg b
    a, b = trim(a), trim(b)
    q = [0] * max(len(a) - len(b) + 1, 1)
    inv = pow(b[-1], -1, P)
    while len(a) >= len(b):
        k = len(a) - len(b)
        c = a[-1] * inv % P
        q[k] = c
        a = sub(a, [0] * k + scale(b, c))
    return trim(q), a


def interpolate(xs, ys):                        # Lagrange: the polynomial through (xs[i], ys[i])
    out = []
    for i, (xi, yi) in enumerate(zip(xs, ys)):
        basis, den = [1], 1
        for j, xj in enumerate(xs):
            if j != i:
                basis = mul(basis, [-xj, 1])
                den = den * (xi - xj) % P
        out = add(out, scale(basis, yi * pow(den, -1, P)))
    return out


if __name__ == "__main__":                      # self-test on random polynomials
    import random
    rng = random.Random(2026)
    for _ in range(200):
        a = [rng.randrange(P) for _ in range(rng.randrange(1, 9))]
        b = [rng.randrange(P) for _ in range(rng.randrange(1, 5))] + [1]
        q, r = divmod_(a, b)
        assert add(mul(q, b), r) == trim(a) and len(r) < len(b)
        xs = rng.sample(range(P), len(a))
        assert interpolate(xs, [ev(a, x) for x in xs]) == trim(a)
    print("poly self-test passed")
```

</details>

```python title="qap.py"
# From R1CS to a QAP over F_97: interpolate columns, divide by Z(X), spot-check.
# For learning only; real provers use FFTs, large fields and a vetted library.
from poly import P, add, divmod_, ev, interpolate, mul, scale, sub
from r1cs import A, B, C, witness

R = [1, 2, 3]                                  # one point per row
Z = mul(mul([-1, 1], [-2, 1]), [-3, 1])        # Z(X) = (X-1)(X-2)(X-3)
U, V, W = ([interpolate(R, [row[j] for row in M]) for j in range(5)]
           for M in (A, B, C))                 # column j as a polynomial


def combine(cols, z):                          # sum of z_j * column_j(X)
    out = []
    for col, zj in zip(cols, z):
        out = add(out, scale(col, zj))
    return out


def quotient(z):                               # H(X) and the remainder
    ab = mul(combine(U, z), combine(V, z))
    return divmod_(sub(ab, combine(W, z)), Z)


if __name__ == "__main__":
    print("A(X), B(X), C(X):", *(combine(M, witness(3)) for M in (U, V, W)))
    h, rem = quotient(witness(3))
    print("honest: H(X) =", h, " remainder =", rem)
    h, rem = quotient([1, 3, 9, 28, 35])
    print("cheat:  remainder =", rem)
    print("spot checks the cheat survives:", [s for s in range(P) if ev(rem, s) == 0])
```

```text id="qap-out"
A(X), B(X), C(X): [80, 27, 90] [35, 49, 16] [78, 33, 92]
honest: H(X) = [96, 82]  remainder = []
cheat:  remainder = [4, 43, 50]
spot checks the cheat survives: [1, 35]
```

Coefficients are printed lowest power first, so $A(X) = 90X^2 + 27X + 80$ and $H(X) = 82X + 96$, with no remainder. The cheating vector with $u = 28$ leaves $50X^2 + 43X + 4$, which vanishes at only two points: $X = 1$, the point of row 1, which the cheat still satisfies, and one more by chance. A spot check at a random point catches this cheat with probability $95/97$, provided the point is secret or chosen after the prover has committed.

![A flow chart. A box "Program (Rust, C, circom)" leads to "Arithmetic circuit over F_p", which splits into three columns. Left: "R1CS, rows of products" to "QAP, divide by Z(X)" to "Groth16, pairings". Middle: "PLONK table, selectors and copies" to "KZG or IPA, commit columns" to "PLONK, Halo 2, one setup or none". Right: "AIR, execution trace" to "Merkle and FRI, low-degree test" to "STARK, hashes only".](figures/pipeline.svg)

*Figure 2. From a program to a proof. Each column is one family of proof systems. IPA is the inner-product argument, the commitment method of Bulletproofs and Halo 2.*

Every toolchain follows Figure 2: a program becomes an arithmetic circuit, then a constraint system, then polynomials. Groth16 uses R1CS and the QAP, PLONK its own table, and STARKs an execution trace.

<Quiz id="q2" />

## Pairings as a black box {#pairings}

The verifier must test $A(s)B(s) = C(s) + H(s)Z(s)$ without seeing the polynomials or, in Groth16, $s$. As [pairings and BLS signatures](/pairings-and-bls-signatures) explained, a pairing is a map $e : \mathbb{G}_1 \times \mathbb{G}_2 \to \mathbb{G}_T$ between groups of prime order $q$ that is bilinear, $e(g_1^a, g_2^b) = e(g_1, g_2)^{ab}$, non-degenerate and efficiently computable, while discrete logarithms stay hard in all three groups.

Bilinearity gives exactly one multiplication in the exponent. Given $g_1^a$, $g_2^b$ and $g_1^c$, anyone can test $ab = c$ by comparing $e(g_1^a, g_2^b)$ with $e(g_1^c, g_2)$, without learning $a$, $b$ or $c$. A second multiplication is out of reach, because outputs in $\mathbb{G}_T$ cannot be paired again, so a pairing-based verifier checks quadratic relations only; the QAP, with its single product $A(X)B(X)$, has that shape.

The programs use a toy pairing. All three groups are the subgroup of order 97 in the integers modulo 389, generated by 16, and $e(g^a, g^b) = g^{ab}$ is computed from a table of discrete logarithms. The map is bilinear, but discrete logarithms are trivial in so small a group, so it tests the algebra and protects nothing. Its exponents are elements of $\mathbb{F}_{97}$, the QAP's field.

<details><summary>Full program: the toy pairing</summary>

```python title="toypair.py"
# A toy pairing: G is the subgroup of order 97 in the integers mod 389, generator 16.
# e(g^a, g^b) = g^(ab) is computed with a table of discrete logarithms, which only a
# tiny group allows. For learning only; real pairings use elliptic curves and a vetted library.
Q, PG, G = 97, 389, 16
LOG = {pow(G, i, PG): i for i in range(Q)}          # the brute-force discrete-log table


def gexp(a):                                        # g^a
    return pow(G, a % Q, PG)


def gmul(x, y):                                     # the group operation
    return x * y % PG


def gpow(x, k):                                     # x^k
    return pow(x, k % Q, PG)


def pair(x, y):                                     # e(x, y), bilinear by construction
    return gexp(LOG[x] * LOG[y])


if __name__ == "__main__":
    assert (PG - 1) % Q == 0 and len(LOG) == Q and pow(G, Q, PG) == 1
    for a, b in [(2, 3), (40, 77), (96, 96)]:
        assert pair(gexp(a), gexp(b)) == pair(gexp(a * b), G) == gpow(pair(G, G), a * b)
    print("toy pairing: order", Q, "bilinear on the tested pairs")
```

</details>

Real systems use one of two curves. **BN254** (alt_bn128) is the curve of the pairing precompiles that Ethereum added in its Byzantium upgrade in 2017, and most on-chain SNARK verifiers use it. Better number-field-sieve attacks lowered its security to at most about 100 bits, and on 6 December 2026 the Ethereum Foundation warned that it should now be treated as insecure even against classical attackers, after an unreviewed preprint reported costed attacks below 80 bits; it asked rollups, bridges and applications using BN254 proofs to re-examine their defences. **BLS12-381**, designed by Sean Bowe in 2017 for Zcash's Sapling upgrade and also used for Ethereum's consensus signatures, has compressed points of 48 bytes in $\mathbb{G}_1$ and 96 bytes in $\mathbb{G}_2$. Its security, often quoted as 128 bits, is about 126 bits by the IRTF draft on pairing-friendly curves and 117 to 120 by an NCC Group estimate.

<Quiz id="q3" />

## Groth16 {#groth16}

Jens Groth's construction of 2016 is the most influential pairing-based SNARK, with the smallest proofs and fastest verification in production; Zcash's Sapling pool and many on-chain verifiers use it.

**Setup.** Sample five secret field elements $\tau, \alpha, \beta, \gamma, \delta$, the **toxic waste**. The structured reference string holds group elements built from them, such as $g_1^{\tau^i}$, combinations involving $\alpha\tau^i$ and $\beta\tau^i$, $g_2^{\gamma}$ and $g_2^{\delta}$: enough for the prover to evaluate the QAP polynomials at $\tau$ in the exponent. The verification key is a small constant part of it. Then the secrets are destroyed.

**Proof.** The prover computes $H(X)$ and three group elements: $A \in \mathbb{G}_1$ encodes $A(\tau)$, shifted by $\alpha$ and blinded by a random multiple of $\delta$; $B \in \mathbb{G}_2$ does the same for $B(\tau)$ with $\beta$; and $C \in \mathbb{G}_1$ carries the rest of the QAP identity: the private part of $\mathbf{z}$, the term $H(\tau)Z(\tau)$ and terms that cancel the blinding.

**Verification.** The verification key holds $L_j = g_1^{(\beta A_j(\tau) + \alpha B_j(\tau) + C_j(\tau))/\gamma}$ for each public variable $j \in \mathrm{io}$, including $z_1 = 1$. The verifier accepts when

$$
\begin{aligned}
e(A, B) ={}& e(g_1^{\alpha}, g_2^{\beta}) \cdot e(C, g_2^{\delta})\\
&\cdot e\Big(\textstyle\prod_{j \in \mathrm{io}} L_j^{z_j},\ g_2^{\gamma}\Big).
\end{aligned}
$$

The factor $e(g_1^{\alpha}, g_2^{\beta})$ is fixed and precomputed, so a verification costs three pairings and a small multi-exponentiation over the public inputs, a few milliseconds on a 256-bit pairing curve.

> [!THEOREM] Groth16 (Groth, 2016)
> In the generic group model, Groth16 is a zk-SNARK for QAP satisfiability with proofs of three group elements, verification by three pairings and a setup whose size grows linearly with the circuit. Fuchsbauer, Kiltz and Loss (2018) proved it again in the algebraic group model, assuming that a $q$-type discrete-logarithm problem is hard.

In the generic group model the adversary uses the group only through an oracle for its operations; in the algebraic group model it must explain every group element it outputs as a combination of elements it has seen. Both are idealised, and Groth16 has no proof in the standard model.

On BLS12-381 a proof is two $\mathbb{G}_1$ elements and one $\mathbb{G}_2$ element, $48 + 96 + 48 = 192$ bytes. In the program below an honest proof for the running example in the toy group verifies, while the same proof for $y = 36$ and a proof from the cheating vector fail. A forger who kept the toxic waste picks any $A$ and $B$ and solves the verification equation for $C$, and the false $y = 36$ is accepted.

<details><summary>Full program: Groth16 in the toy group</summary>

```python title="groth16.py"
# Groth16 for y = x^3 + x + 5 in the toy pairing group: setup, prove, verify, forge.
# For learning only: the group is tiny, and real systems use a vetted library.
from poly import P, divmod_, ev, mul, sub
from qap import U, V, W, Z, combine
from r1cs import witness
from toypair import G, gexp, gmul, gpow, pair

PUB = [0, 4]                                        # z_1 = 1 and y are public; x, t, u are private
alpha, beta, gamma, delta, tau = 11, 23, 31, 47, 61  # toxic waste: deleted after setup
inv = lambda a: pow(a, -1, P)
K = [(beta * ev(U[j], tau) + alpha * ev(V[j], tau) + ev(W[j], tau)) % P for j in range(5)]

# Proving key: group elements only. The prover never sees the five secrets.
pk = {"a": gexp(alpha), "b": gexp(beta), "d": gexp(delta),
      "pw": [gexp(pow(tau, i, P)) for i in range(3)],
      "priv": {j: gexp(K[j] * inv(delta)) for j in range(5) if j not in PUB},
      "hz": [gexp(pow(tau, i, P) * ev(Z, tau) * inv(delta)) for i in range(2)]}
# Verification key: e(g^alpha, g^beta), g^gamma, g^delta and one element per public input.
vk = {"ab": pair(gexp(alpha), gexp(beta)), "g": gexp(gamma), "d": gexp(delta),
      "L": {j: gexp(K[j] * inv(gamma)) for j in PUB}}


def msm(bases, scalars):                            # product of bases[i]^scalars[i]
    out = 1
    for b, s in zip(bases, scalars):
        out = gmul(out, gpow(b, s))
    return out


def prove(z, r, s):                                 # r and s are the prover's blinding values
    a, b, c = combine(U, z), combine(V, z), combine(W, z)
    h, _ = divmod_(sub(mul(a, b), c), Z)            # a cheat would drop a nonzero remainder here
    A = gmul(pk["a"], gmul(msm(pk["pw"], a), gpow(pk["d"], r)))
    B = gmul(pk["b"], gmul(msm(pk["pw"], b), gpow(pk["d"], s)))
    C = msm([pk["priv"][j] for j in pk["priv"]], [z[j] for j in pk["priv"]])
    C = gmul(C, msm(pk["hz"], h))
    C = gmul(C, gmul(gpow(A, s), gmul(gpow(B, r), gpow(pk["d"], -r * s))))
    return A, B, C


def verify(y, proof):                               # e(A,B) = e(a,b) e(L, g^gamma) e(C, g^delta)
    A, B, C = proof
    L = gmul(vk["L"][0], gpow(vk["L"][4], y))
    return pair(A, B) == gmul(vk["ab"], gmul(pair(L, vk["g"]), pair(C, vk["d"])))


proof = prove(witness(3), r=5, s=9)
print("proof (A, B, C):", proof, " verifies for y = 35:", verify(35, proof))
print("same proof for y = 36:", verify(36, proof))
print("proof from the cheating z:", verify(35, prove([1, 3, 9, 28, 35], r=5, s=9)))
a, b = 2, 3                                         # with the toxic waste, pick any A, B and solve for C
pub36 = (K[0] + 36 * K[4]) % P
forged = (gexp(a), gexp(b), gexp((a * b - alpha * beta - pub36) * inv(delta)))
print("forged proof for y = 36 using the toxic waste:", verify(36, forged))
```

```text id="groth16-out"
proof (A, B, C): (119, 42, 327)  verifies for y = 35: True
same proof for y = 36: False
proof from the cheating z: False
forged proof for y = 36 using the toxic waste: True
```

</details>

> [!DEEPER] Going deeper: why the equation balances
> Work in the exponent. Write $U = \sum_j z_j A_j(\tau)$, $V = \sum_j z_j B_j(\tau)$, $W = \sum_j z_j C_j(\tau)$ and $K_j = \beta A_j(\tau) + \alpha B_j(\tau) + C_j(\tau)$. With blinding values $r$ and $s$, the prover's elements are
>
> $$
> \begin{aligned}
> A &= \alpha + U + r\delta,\qquad B = \beta + V + s\delta,\\
> C &= \frac{\sum_{j \notin \mathrm{io}} z_j K_j + H(\tau)Z(\tau)}{\delta}\\
> &\quad + sA + rB - rs\delta.
> \end{aligned}
> $$
>
> Multiplying out and using $UV = W + H(\tau)Z(\tau)$ gives
>
> $$
> \begin{aligned}
> AB ={}& \alpha\beta + (\beta U + \alpha V + W)\\
> &+ H(\tau)Z(\tau)\\
> &+ \delta(s\alpha + sU + r\beta + rV + rs\delta),
> \end{aligned}
> $$
>
> and $\delta C$ equals the private part of $\sum_j z_j K_j$ plus $H(\tau)Z(\tau)$ plus the same $\delta(\dots)$ term. Since $\beta U + \alpha V + W = \sum_j z_j K_j$, the public part supplied by the $L_j$ completes the sum, which is the verification equation. Dividing by $\gamma$ for public variables and by $\delta$ for private ones keeps the prover from moving terms between the two sums, and the random $r$ and $s$ make $A$ and $B$ uniformly random, which gives zero knowledge.

**Trade-offs.** The setup belongs to one circuit, and changing a single constraint needs a new ceremony. A leak of the toxic waste allows forged proofs that look valid, so ceremonies run as multi-party computations with 1-of-$N$ trust, as in [trusted setup](/commitments-and-zero-knowledge-proofs#trusted-setup).

<Quiz id="q4" />

## KZG polynomial commitments {#kzg}

PLONK separates the polynomial identities from the setup by committing to polynomials explicitly, with the scheme of Kate, Zaverucha and Goldberg (2010), called **KZG**: one group element commits to a polynomial of degree at most $d$, and one more opens it at any point.

> [!DEFINITION] KZG commitment
> Setup picks a secret $\tau \in \mathbb{F}_q$ and publishes $g, g^{\tau}, \dots, g^{\tau^d}$ together with $g_2$ and $g_2^{\tau}$.
> - **Commit** to $f(X) = \sum_{i \le d} f_i X^i$ with $\mathrm{Com}(f) = g^{f(\tau)} = \prod_i (g^{\tau^i})^{f_i}$.
> - **Open** at $z$ by sending $y = f(z)$ and $\pi = g^{q(\tau)}$, where $q(X) = (f(X) - y)/(X - z)$.
> - **Verify** by checking $e(\mathrm{Com}(f) \cdot g^{-y}, g_2) = e(\pi, g_2^{\tau} g_2^{-z})$.

The check is the identity $f(\tau) - f(z) = q(\tau)(\tau - z)$ in the exponent. It holds because $z$ is a root of $f(X) - f(z)$, so $X - z$ divides it (the polynomial remainder theorem). For a false $y \ne f(z)$ the division leaves a remainder, and a valid $\pi$ would be $g$ raised to $(f(\tau) - y)/(\tau - z)$, which, under KZG's assumptions, nobody can compute without $\tau$.

![Four boxes in a column joined by arrows. Setup publishes powers of a secret tau and deletes it. Commit gives C, g raised to f(tau), which is 49 for the running polynomial. Open at z = 3 gives y = 35 and the proof, g raised to q(tau), which is 361. Verify compares two pairings, which agree for y = 35 and not for y = 36.](figures/kzg.svg)

*Figure 3. KZG on the running polynomial, with the values from the toy group.*

The program commits to the running polynomial $f(X) = X^3 + X + 5$ with $\tau = 61$.

```python title="kzg.py"
# KZG in the toy pairing group: commit, open, verify, then forge with tau.
# For learning only; real systems use BLS12-381 and a vetted library.
from poly import P, divmod_, ev, sub
from toypair import G, gexp, gmul, gpow, pair

tau = 61                                  # toxic waste: the setup deletes it
SRS = [gexp(pow(tau, i, P)) for i in range(4)]   # g^(tau^i), i = 0..3
G2_TAU = gexp(tau)


def commit(f):                            # g^f(tau), from the SRS alone
    c = 1
    for fi, s in zip(f, SRS):
        c = gmul(c, gpow(s, fi))
    return c


def open_at(f, z):                        # q(X) = (f(X) - f(z)) / (X - z)
    q, r = divmod_(sub(f, [ev(f, z)]), [-z, 1])
    return ev(f, z), commit(q)


def verify(c, z, y, proof):               # e(C / g^y, g) = e(proof, g^tau / g^z)
    return pair(gmul(c, gexp(-y)), G) == pair(proof, gmul(G2_TAU, gexp(-z)))


f = [5, 1, 0, 1]                          # f(X) = X^3 + X + 5
c = commit(f)
y, proof = open_at(f, 3)
print("C =", c, " f(3) =", y, " proof =", proof, " ok:", verify(c, 3, y, proof))
print("same proof, claim f(3) = 36:", verify(c, 3, 36, proof))
fake = gexp((ev(f, tau) - 36) * pow(tau - 3, -1, P))   # needs tau
print("forged proof, claim f(3) = 36:", verify(c, 3, 36, fake))
```

```text id="kzg-out"
C = 49  f(3) = 35  proof = 361  ok: True
same proof, claim f(3) = 36: False
forged proof, claim f(3) = 36: True
```

The proof of $f(3) = 35$ verifies and does not support $f(3) = 36$, but whoever knows $\tau$ can open the commitment to any value, so a KZG setup is still a trusted setup. Two properties matter for PLONK: the commitment and the opening are one group element each whatever the degree, while the reference string grows linearly with $d$; and the string depends only on $d$, so one ceremony serves every circuit up to that size.

## PLONK: one setup for every circuit {#plonk}

Groth16's setup is tied to its circuit: the Sapling parameters cannot serve a different circuit, and an upgrade needs a new ceremony with tens of contributors. Sonic (Maller, Bowe, Kohlweiss and Meiklejohn, 2019), PLONK (Gabizon, Williamson and Ciobotaru, 2019) and Marlin (Chiesa and coauthors, 2020) use a **universal and updatable** setup instead: a KZG reference string that depends only on a size bound. Updatable means anyone can later re-randomise the string with fresh secret randomness, and it stays secure if any one participant was honest. The setup is still trusted, once, and covers circuits only up to its bound $d$.

PLONK, short for "permutations over Lagrange-bases for oecumenical noninteractive arguments of knowledge", replaces R1CS with a table. Each row has three wire values $a, b, c$ and five **selector** constants, and must satisfy

$$
q_L a + q_R b + q_O c + q_M ab + q_C = 0.
$$

With $q_M = 1$, $q_O = -1$ and the rest 0 a row says $ab = c$; with $q_L = q_R = 1$ and $q_O = -1$ it says $a + b = c$; $q_C$ adds a constant; and $q_L = 1$, $q_M = -1$ with $b$ wired to $a$ says $a - a^2 = 0$, so $a$ is a bit. The running example takes four rows:

| Row | $q_L$ | $q_R$ | $q_O$ | $q_M$ | $q_C$ | $a$ | $b$ | $c$ | Meaning |
|---|---|---|---|---|---|---|---|---|---|
| 1 | 0 | 0 | −1 | 1 | 0 | 3 | 3 | 9 | $x \cdot x = t$ |
| 2 | 0 | 0 | −1 | 1 | 0 | 9 | 3 | 27 | $t \cdot x = u$ |
| 3 | 1 | 1 | −1 | 0 | 5 | 27 | 3 | 35 | $u + x + 5 = y$ |
| 4 | 1 | 0 | 0 | 0 | −35 | 35 | 0 | 0 | $y = 35$ |

Real PLONK brings public inputs in through a separate public-input polynomial; the last row uses a constant to keep the toy short.

**Copy constraints.** Nothing in the rows forces the $x$ of row 1 to equal the $x$ of rows 2 and 3. PLONK groups the twelve wire positions that must carry equal values into the cycles of a permutation $\sigma$ ($x$ at $a_1, b_1, b_2, b_3$, $t$ at $c_1, a_2$, $u$ at $c_2, a_3$, $y$ at $c_3, a_4$) and proves that the wire vector $w$ is unchanged when its entries move along $\sigma$. For random challenges $\beta$ and $\gamma$ it compares

$$
\prod_{i} (w_i + \beta i + \gamma) = \prod_{i} (w_i + \beta\,\sigma(i) + \gamma),
$$

which agree whenever every cycle carries one value, and otherwise only with small probability. PLONK proves this with a **grand product**: a polynomial $z(X)$ that accumulates the ratio of the two products row by row and must return to 1. The program checks both parts for the honest wires and for a cheat whose rows all hold ($2 \cdot 2 = 4$, $9 \cdot 3 = 27$, $27 + 3 + 5 = 35$) although its $x$ is 2 in row 1 and 3 elsewhere.

<details><summary>Full program: PLONK rows and the permutation check</summary>

```python title="plonk.py"
# PLONK's constraint rows and permutation argument for y = x^3 + x + 5, y = 35, over F_97.
# For learning only; real PLONK works with polynomials, commitments and a vetted library.
import hashlib

P = 97
#        qL  qR  qO qM  qC         row meaning
SEL = [(0, 0, -1, 1, 0),        # a * b = c      x * x = t
       (0, 0, -1, 1, 0),        # a * b = c      t * x = u
       (1, 1, -1, 0, 5),        # a + b + 5 = c  u + x + 5 = y
       (1, 0, 0, 0, -35)]       # a - 35 = 0     y = 35
# Wire positions 0-3 are a1..a4, 4-7 are b1..b4, 8-11 are c1..c4.
# Copy constraints: x sits at a1, b1, b2, b3; t at c1, a2; u at c2, a3; y at c3, a4.
CYCLES = [[0, 4, 5, 6], [8, 1], [9, 2], [10, 3]]
SIGMA = list(range(12))
for cyc in CYCLES:
    for i, pos in enumerate(cyc):
        SIGMA[pos] = cyc[(i + 1) % len(cyc)]        # each position points to the next copy


def rows_ok(w):
    a, b, c = w[0:4], w[4:8], w[8:12]
    return all((qL * a[i] + qR * b[i] + qO * c[i] + qM * a[i] * b[i] + qC) % P == 0
               for i, (qL, qR, qO, qM, qC) in enumerate(SEL))


def products(w, beta, gamma):                       # equal when w is constant on every cycle of SIGMA
    num = den = 1
    for i in range(12):
        num = num * (w[i] + beta * i + gamma) % P
        den = den * (w[i] + beta * SIGMA[i] + gamma) % P
    return num, den


def challenges(w):                                  # Fiat-Shamir: hash the committed wires
    d = hashlib.sha256(b"plonk" + bytes(w)).digest()
    return d[0] % P, d[1] % P


honest = [3, 9, 27, 35, 3, 3, 3, 0, 9, 27, 35, 0]
cheat = [2, 9, 27, 35, 2, 3, 3, 0, 4, 27, 35, 0]   # x = 2 in row 1, x = 3 later, t = 4 and 9
for name, w in [("honest", honest), ("cheat", cheat)]:
    beta, gamma = challenges(w)
    print(f"{name}: rows hold {rows_ok(w)}, beta = {beta}, gamma = {gamma},"
          f" products {products(w, beta, gamma)}")
fooled = sum(len(set(products(cheat, b, g))) == 1 for b in range(P) for g in range(P))
print(f"challenge pairs that would accept the cheat: {fooled} of {P * P}")
```

</details>

```text id="plonk-out"
honest: rows hold True, beta = 79, gamma = 79, products (31, 31)
cheat: rows hold True, beta = 87, gamma = 1, products (0, 27)
challenge pairs that would accept the cheat: 930 of 9409
```

The challenges come from hashing the wires (Fiat-Shamir). The honest products agree and the cheat's differ. Over all $97^2 = 9409$ challenge pairs, 930 would accept the cheat, about 9.9 percent. Each product is a polynomial of degree 12 in the two challenges, so by the Schwartz-Zippel lemma at most a fraction $12/97$, about 12.4 percent, of the pairs can make them equal.

**The proof.** Real PLONK indexes the rows by the powers of a root of unity $\omega$, and each column becomes a polynomial in the Lagrange basis. The prover commits with KZG to the wire polynomials $a(X), b(X), c(X)$, then to the grand product $z(X)$, then to a quotient $t(X)$ showing that the row and permutation identities vanish on every row. At a Fiat-Shamir point $\zeta$ the prover opens the polynomials, and $z(X)$ also at $\zeta\omega$ (the next row); the verifier rebuilds one identity from the opened values.

> [!THEOREM] PLONK (Gabizon, Williamson and Ciobotaru, 2019)
> If a $q$-type discrete-logarithm problem is hard in the pairing groups, then in the algebraic group model, with Fiat-Shamir modelled as a random oracle, PLONK is a zk-SNARK with a universal, updatable setup, proofs of constant size and verification with a constant number of pairings.

A proof is about half a kilobyte: 9 group elements and 6 field elements, about 480 bytes on BN254 with 32-byte compressed points, in the version most analyses cite. The latest version of the paper gives a smallest-proof variant with 7 group elements and 7 field elements, and two more group elements buy a faster prover.

<Quiz id="q5" />

## Halo 2 and recursion {#halo2}

Halo 2, which the Electric Coin Company built on the Halo work of Bowe, Grigg and Hopwood (2019), keeps PLONK's table (PLONKish arithmetisation) and removes the trusted setup. In place of KZG it uses an inner-product argument (IPA) like that of Bulletproofs, which needs only a discrete-logarithm group with public generators. Checking such an opening takes time linear in the polynomial's size, and Halo amortises that work across proofs. Halo 2 has proved Zcash's Orchard pool since the NU5 upgrade of 31 May 2022.

Halo 2 runs on the **Pasta** curves, Pallas and Vesta, which form a cycle: the group order of each equals the size of the other's base field. That makes **recursion** practical. A verifier is a computation, so it can be written as a circuit, and a proof can attest that an earlier proof verified. Since one curve's scalars are the other's coordinates, a verifier circuit for a Pallas proof uses native arithmetic over Vesta, and back. Chained like this, one small proof can stand for a whole chain of blocks. "No setup" holds for the inner-product version on Pasta; forks that use KZG on BN254 need a setup again.

<Quiz id="q6" />

## STARKs: proofs from hash functions {#starks}

Universal setups still need a trusted ceremony, and every system so far rests on discrete logarithms, which a large quantum computer would break. A **STARK**, a scalable transparent argument of knowledge (Ben-Sasson, Bentov, Horesh and Riabzev, 2018), uses only a hash function and public randomness; transparent means the setup holds no secret.

**Execution traces.** A STARK describes the computation by an **algebraic intermediate representation** (AIR): states $\mathbf{s}_0, \dots, \mathbf{s}_T \in \mathbb{F}^w$ (one row per step, $w$ columns), transition constraints of constant degree, $\mathcal{T}(\mathbf{s}_i, \mathbf{s}_{i+1}) = 0$ for every step, and boundary constraints on chosen rows. An R1CS is a static circuit; an AIR is a machine running in time, which suits virtual machines that repeat one step many times. Each column is interpolated into a trace polynomial through its $T + 1$ points, and honest execution means each constraint polynomial is divisible by the vanishing polynomial of its rows, as in the QAP.

The program's trace is the Fibonacci sequence modulo 97, eight rows 1, 1, 2, 3, 5, 8, 13, 21 in one column, placed on the powers of $\omega = 5^{12}$, which has order 8 in $\mathbb{F}_{97}$. The transition constraint is $T(\omega^2 X) - T(\omega X) - T(X) = 0$ on the first six rows; boundary constraints, which the toy skips, would fix $T(1) = T(\omega) = 1$.

**Low-degree testing.** Commitments now come from Merkle trees. The prover evaluates each polynomial on a larger domain, here a coset four times the size of the trace, and publishes the Merkle root of the values. A coset is the powers of a root of unity all multiplied by one fixed shift; here it has 32 points, the powers of an element of order 32 times 5, so that $x$ and $-x$ are both in the set. The evaluations form a codeword of a Reed-Solomon code (Reed and Solomon, 1960), and the verifier needs evidence that they really come from a polynomial of low degree. The most efficient known low-degree test, by the same four authors (2018), is **FRI**, which stands for fast Reed-Solomon interactive oracle proof of proximity.

**FRI folding.** Split $f$ into even and odd parts, $f(X) = f_0(X^2) + X f_1(X^2)$, each of degree at most $d/2$. With a random $\alpha$ the next function is

$$
f^{\mathrm{new}}(Y) = f_0(Y) + \alpha f_1(Y),
$$

defined on the squares of the domain, a set of half the size, and computable from the committed values because $f_0(x^2) = (f(x) + f(-x))/2$ and $f_1(x^2) = (f(x) - f(-x))/(2x)$. After $\log_2 d$ rounds the function is a constant, which the verifier reads directly. In the spot checks the verifier asks, at a few random positions, for $f(x)$ and $f(-x)$ with their Merkle paths and checks that they fold to the committed value at $x^2$. Each layer costs $O(\log d)$ hashes per query, so the proof holds $O(\log^2 d)$ hashes and field elements.

![Four rows of cells that halve in length: 32 values of degree below 8, then 16 and 8 values, and finally 4 equal values, each row committed by a Merkle root. Between rows, the fold uses a challenge alpha taken from the previous root. In each row a point x and its negative are highlighted and joined to the single cell at x squared in the row below.](figures/fri.svg)

*Figure 4. FRI on the toy domain. One query follows a point and its negative down every layer.*

A full STARK commits to the trace evaluations and the constraint quotient, runs FRI on them and opens them at random points to check the constraints. The program does this in miniature: it interpolates the trace polynomial (degree 7), checks the transition quotient, evaluates on a coset of 32 points and runs FRI with SHA-256 Merkle trees and Fiat-Shamir challenges. It also checks the split at $x = 5$: $f(5) = f_0(25) + 5 f_1(25)$ and $f_0(25) = (f(5) + f(-5))/2$.

<details><summary>Full program: a STARK skeleton with FRI</summary>

```python title="stark.py"
# A STARK skeleton over F_97: a Fibonacci trace (the AIR), its constraint quotient,
# then FRI with Merkle commitments on a coset of 32 points. Only SHA-256 is used.
# For learning only; real STARKs use large fields, many queries and a vetted library.
import hashlib
from poly import P, divmod_, ev, interpolate, mul, sub

W8, W32, SHIFT = pow(5, 12, P), pow(5, 3, P), 5    # 5 generates all of F_97*; 96 = 8 * 12 = 32 * 3
H8 = [pow(W8, i, P) for i in range(8)]


def trace(n=8):
    s = [1, 1]
    while len(s) < n:
        s.append((s[-1] + s[-2]) % P)
    return s


def transition_quotient(s):                         # T(w^2 X) - T(w X) - T(X) over Z(X) on rows 0..5
    T = interpolate(H8, s)
    shift = lambda k: [c * pow(W8, k * i, P) for i, c in enumerate(T)]   # T(w^k X)
    num = sub(sub(shift(2), shift(1)), T)
    zt = [1]
    for x in H8[:6]:
        zt = mul(zt, [-x, 1])
    return T, divmod_(num, zt)


def merkle(leaves):                                 # all layers of a Merkle tree, root last
    layer = [hashlib.sha256(bytes([v])).digest() for v in leaves]
    tree = [layer]
    while len(layer) > 1:
        layer = [hashlib.sha256(layer[i] + layer[i + 1]).digest() for i in range(0, len(layer), 2)]
        tree.append(layer)
    return tree


def path(tree, i):                                  # sibling hashes from leaf i to the root
    out = []
    for layer in tree[:-1]:
        out.append(layer[i ^ 1])
        i //= 2
    return out


def check_path(root, value, i, sibs):
    h = hashlib.sha256(bytes([value])).digest()
    for s in sibs:
        h = hashlib.sha256(h + s if i % 2 == 0 else s + h).digest()
        i //= 2
    return h == root


def fold(vals, xs, alpha):                          # f_new(x^2) = f_even(x^2) + alpha * f_odd(x^2)
    n, half = len(vals), len(vals) // 2
    inv2 = pow(2, -1, P)
    new = [((vals[i] + vals[i + half]) * inv2
            + alpha * (vals[i] - vals[i + half]) * inv2 * pow(xs[i], -1, P)) % P for i in range(half)]
    return new, [x * x % P for x in xs[:half]]


def fri_prove(vals):                                # commit, fold until 4 values are left
    xs = [SHIFT * pow(W32, i, P) % P for i in range(len(vals))]   # x and -x sit 16 apart
    layers, trees = [vals], [merkle(vals)]
    while len(layers[-1]) > 4:
        alpha = trees[-1][-1][0][0] % P                # Fiat-Shamir: alpha from the Merkle root
        new, xs = fold(layers[-1], xs, alpha)
        layers.append(new)
        trees.append(merkle(new))
    return layers, trees


def fri_query(layers, trees, i):                    # spot-check one index through every layer
    xs = [SHIFT * pow(W32, k, P) % P for k in range(len(layers[0]))]
    for k in range(len(layers) - 1):
        n = len(layers[k])
        j, half = i % (n // 2), n // 2
        root, alpha = trees[k][-1][0], trees[k][-1][0][0] % P
        for idx in (j, j + half):
            if not check_path(root, layers[k][idx], idx, path(trees[k], idx)):
                return False
        new, _ = fold([layers[k][j], layers[k][j + half]], [xs[j], xs[j + half]], alpha)
        if new[0] != layers[k + 1][j]:
            return False
        xs, i = [x * x % P for x in xs[: n // 2]], j
    return len(set(layers[-1])) == 1                # the last layer must be a constant


s = trace()
T, (q, rem) = transition_quotient(s)
print("trace:", s)
print("transition quotient:", q, " remainder:", rem)
_, (_, rem_bad) = transition_quotient(s[:5] + [9] + s[6:])
print("tampered trace (8 changed to 9): remainder", rem_bad)

assert len(T) == 8                                  # degree 7, so 8 coefficients
f0, f1 = T[0::2], T[1::2]                            # T(X) = f0(X^2) + X f1(X^2)
print("split check at x = 5:", ev(T, 5) == (ev(f0, 25) + 5 * ev(f1, 25)) % P,
      ev(f0, 25) == (ev(T, 5) + ev(T, -5)) * pow(2, -1, P) % P)

lde = [ev(T, SHIFT * pow(W32, i, P)) for i in range(32)]   # 8 trace values spread to 32 points
layers, trees = fri_prove(lde)
print("FRI layer sizes:", [len(v) for v in layers], " last layer:", layers[-1])
queries = [b % 32 for b in hashlib.sha256(trees[-1][-1][0]).digest()[:4]]
print("queries", queries, "pass:", all(fri_query(layers, trees, i) for i in queries))

junk = [b % P for b in hashlib.sha256(b"not a polynomial").digest()]
layers, trees = fri_prove(junk)
print("random 32 values, last layer:", layers[-1],
      " queries pass:", all(fri_query(layers, trees, i) for i in queries))
```

</details>

```text id="stark-out"
trace: [1, 1, 2, 3, 5, 8, 13, 21]
transition quotient: [53, 28]  remainder: []
tampered trace (8 changed to 9): remainder [95, 22, 17, 16, 33, 11]
split check at x = 5: True True
FRI layer sizes: [32, 16, 8, 4]  last layer: [66, 66, 66, 66]
queries [3, 29, 5, 13] pass: True
random 32 values, last layer: [21, 66, 77, 8]  queries pass: False
```

The honest trace divides cleanly, with quotient $28X + 53$; changing the sixth entry from 8 to 9 leaves a remainder. Three folds take 32 values to four equal values, and all four queries pass. Random values, which match no low-degree polynomial, end in four different values and fail. FRI shows only that a function is close to a low-degree polynomial, and the number of queries sets how close; real STARKs run many more queries over far larger fields.

> [!THEOREM] STARKs (Ben-Sasson, Bentov, Horesh and Riabzev, 2018)
> In the random oracle model, instantiated with a collision-resistant hash function, there is a STARK for AIR computations of length $T$ with no setup, whose proof has size $O(\log^2 T)$, whose prover runs in time quasi-linear in $T$, and whose verifier runs in time polylogarithmic in $T$. It uses no groups, pairings or discrete logarithms, so it is plausibly secure against quantum computers.

**Trade-offs.** STARK proofs take tens to a couple of hundred kilobytes, against a few hundred bytes for pairing SNARKs, and verify in tens of milliseconds instead of a few. In return there is no setup, security rests on hashing, and provers scale well to long traces. The post-quantum argument is plausible, tied to the hash assumptions, and lost when a STARK is wrapped in a pairing SNARK for cheap on-chain verification. StarkWare's STARKs power StarkEx, a scaling engine for single applications (dYdX before its move to its own chain, Sorare, ImmutableX), and Starknet, a general-purpose rollup programmed in Cairo and proved by S-two since 3 November 2025.

<Quiz id="q7" />

## Where these proofs are deployed {#applications}

**Zcash**, launched on 28 October 2016, was the first widely deployed cryptocurrency to hide sender, receiver and amount with zk-SNARKs. A shielded spend proves that the spent note's commitment is in the global Merkle tree of note commitments, that the revealed **nullifier** (a value computed from the note together with the spender's key, which nodes refuse to accept twice, stopping double spends) is computed correctly, and that values balance. The proof system depends on the pool. Sprout first used BCTV14 through libsnark, then Groth16 from the Sapling upgrade on. Sapling, activated on 29 October 2018 at block 419,200, uses Groth16 on BLS12-381 and cut proving time from about 40 seconds to a few seconds, with about 40 MB of memory. Orchard uses Halo 2 and needs no ceremonies.

**Aztec** runs private smart contracts on Ethereum with PLONK-family proofs and added **lookup arguments**, which show in one row that a value lies in a precomputed table (Plookup, Gabizon and Williamson, 2020), making range checks and S-box-like steps of AES or SHA-256 cheap. Its Barretenberg library now uses UltraHonk, with UltraPlonk kept as legacy.

**Monero** uses no SNARK but zero-knowledge building blocks throughout. CLSAG ring signatures hide the sender, with rings of 16 members since August 2022, and Bulletproofs+ range proofs on Pedersen commitments, in use since August 2022, hide the amount; stealth addresses hide the recipient. Full-chain membership proofs (FCMP++) are in testing and not yet live.

**zk-rollups** batch thousands of transactions off-chain and post one validity proof, a few kilobytes checked in milliseconds, inheriting the base chain's security. The landscape changes quickly; as of December 2026:

| Rollup | Proof system |
|---|---|
| Starknet | Cairo programs, STARKs from S-two |
| zkSync Era | FRI-based Boojum, plus Airbender proofs for every batch since 21 December 2026 |
| Scroll | a halo2-based zkEVM until April 2025, then OpenVM, a STARK-based RISC-V machine, with halo2 and KZG as the final wrapper |
| Polygon zkEVM | a STARK wrapped in a SNARK; shut down in July 2026 |

Wrapping a STARK in a small SNARK makes the on-chain check cheap but brings back the SNARK's setup and assumptions, and many wrappers end in a BN254 pairing check, which the December 2026 warning covers. The same machinery gives verifiable cloud computation: the client checks a proof instead of rerunning the job.

**Anonymous credentials** let a holder show attributes an issuer signed without revealing the credential, unlinkably across uses. Idemix (Camenisch-Lysyanskaya signatures, 2001) and U-Prove (Brands's discrete-logarithm credentials, 2000) were early sigma-protocol systems; BBS+ (2006) and Coconut (2019) are pairing-based with zero-knowledge proofs. The W3C Verifiable Credentials Data Model 2.0 (May 2025) accommodates zero-knowledge presentations, and the European Digital Identity framework provides selective disclosure; fully unlinkable presentations are under study there and not yet required.

**Proofs of solvency** spread after the exchange collapses of 2022. An exchange publishes a Merkle tree of committed customer balances and a zero-knowledge proof that every leaf is non-negative, that the leaves sum to its stated liabilities and that it controls keys holding at least that total; each customer checks that their balance is in the tree. Binance (with a zk-SNARK) and OKX (with a zk-STARK) published such systems in 2023. Control of keys is weaker than ownership: borrowed or shared funds count as well.

<Quiz id="q8" />

## Choosing a toolchain {#toolchains}

Only small sigma protocols are practical to write by hand; larger statements need a toolchain.

| Toolchain | Language | What it offers |
|---|---|---|
| arkworks | Rust | modular crates for fields, curves, polynomials and constraints; Groth16, Marlin; research |
| circom, snarkjs | circom, JavaScript | circuits compiled to R1CS and a witness generator; Groth16, PLONK and FFLONK proofs in a browser or Node.js |
| halo2 | Rust | PLONKish framework over Pasta: regions of cells, custom constraints, lookups |
| Cairo | Cairo | a register machine whose trace becomes a STARK; Starknet's contract language |
| libsnark, bellman | C++, Rust | the original library, used for Sprout; the Groth16 library written for Sapling |
| gnark | Go | ConsenSys's toolkit for several proof systems |
| Noir | Rust-like | Aztec's language, compiled to a circuit form (ACIR) for several back-ends |
| plonky2, plonky3 | Rust | Polygon's FRI-based libraries; plonky3 underlies zkVMs such as SP1 and OpenVM |

Choose by documentation, libraries, production users and active maintenance, since the field moves quickly. Researchers often reach for arkworks or halo2, application developers for circom or Noir, and high-throughput rollups for STARK stacks such as Cairo or plonky3. Check the default curve too: Groth16 proofs from circom and snarkjs use BN254 unless told otherwise.

## A last exercise: opening a commitment, honestly and not {#last-exercise}

Work in $\mathbb{F}_{97}$ in the exponent, as the toy group does, and commit to $f(X) = X^2 + 2X + 3$ with a KZG setup whose secret is $\tau = 10$. Find the quotient $q(X)$ for an opening at $z = 2$ and check the identity $f(\tau) - f(2) = q(\tau)(\tau - 2)$. Then suppose someone kept $\tau$ and wants to claim $f(2) = 12$: which exponent must the forged proof carry?

> [!SOLUTION] Show solution
> 1. The true value is $f(2) = 4 + 4 + 3 = 11$.
> 2. Divide $f(X) - 11 = X^2 + 2X - 8$ by $X - 2$: since $(X - 2)(X + 4) = X^2 + 2X - 8$, the quotient is $q(X) = X + 4$ with no remainder.
> 3. Check at $\tau = 10$: $f(10) - f(2) = 123 - 11 = 112$, and $q(10)(10 - 2) = 14 \cdot 8 = 112$. Modulo 97 both sides are 15, so the pairing check passes.
> 4. For the false claim the forger needs an exponent $e$ with $f(\tau) - 12 = e(\tau - 2)$, that is
>
>    $$
>    e = \frac{f(10) - 12}{10 - 2} = \frac{111}{8} \pmod{97}.
>    $$
>
> 5. Reduce: $111 \equiv 14$, and the inverse of 8 modulo 97 is 85, because $8 \cdot 85 = 680 = 7 \cdot 97 + 1$. So $e = 14 \cdot 85 = 1190 \equiv 26$.
> 6. Check: $26 \cdot 8 = 208 \equiv 14 \equiv 123 - 12$. The proof $g^{26}$ passes verification for the false value 12. No polynomial $q$ has $q(10) = 26$ and $(X - 2)q(X) = f(X) - 12$, so only knowledge of $\tau$ makes the forgery possible.

The next chapter moves from proving facts about secrets to computing on them, with [secret sharing and multi-party computation](/secret-sharing-and-the-mpc-problem).
