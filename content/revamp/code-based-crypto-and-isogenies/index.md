---
title: "Code-Based Cryptography, Isogenies and the Lessons of SIKE"
slug: "code-based-crypto-and-isogenies"
date: "2026-12-24"
updated: "2026-12-24"
description: "The post-quantum families beyond lattices: error-correcting codes from Hamming to Classic McEliece, HQC and BIKE, isogeny graphs and the attack that broke SIDH and SIKE, oil-and-vinegar signatures and the fall of Rainbow, and what the survivors have in common."
tags: [quantum-computing, post-quantum-cryptography, error-correcting-codes, hamming-code, syndrome-decoding, mceliece, hqc, bike, isogenies, sidh, sike, csidh, sqisign, uov, rainbow]
series: "quantum-computing"
series_order: 38
teaches: [qc-linear-codes, qc-hamming-code, qc-syndrome, qc-syndrome-decoding-problem, qc-information-set-decoding, qc-mceliece, qc-niederreiter, qc-classic-mceliece, qc-quasi-cyclic-codes, qc-bike, qc-hqc, qc-decryption-failure-rate, qc-isogeny, qc-j-invariant, qc-supersingular-isogeny-graph, qc-isogeny-path-finding, qc-sidh, qc-sike-break, qc-kani-attack, qc-csidh, qc-sqisign, qc-mq-problem, qc-uov, qc-rainbow-break, qc-pqc-families]
mentions: [qc-lwe, qc-svp, qc-grover-search, qc-shor-algorithm, qc-fujisaki-okamoto, qc-ml-kem, qc-ml-dsa, qc-fn-dsa, qc-slh-dsa, qc-dihedral-hsp, qc-nist-security-categories, qc-hybrid-key-exchange]
prerequisites: [hash-based-signatures, ml-kem-fo-transform-and-hybrids, lattice-signatures-from-schnorr, learning-with-errors, lattices, grovers-search, what-shor-breaks]
merged_from: []
---

Apart from SLH-DSA, every post-quantum standard published by NIST so far rests on lattices. A structural attack on module lattices would take ML-KEM and ML-DSA down together, so cryptographers keep other hard problems in reserve. This chapter visits three of them: decoding a random error-correcting code, finding a path between elliptic curves in a graph of isogenies, and solving a system of quadratic equations. Each family has a scheme that has survived for decades and a scheme that collapsed in public, and comparing the two is the main lesson of the chapter.

The programs in this chapter are small toys for learning; real systems use a vetted library.

## A code you can decode by hand {#hamming}

A noisy channel flips bits, and an **error-correcting code** adds redundancy so that the receiver can detect and repair the damage. The simplest is repetition: repeat each bit three times and let the receiver go with whichever value appears twice. It repairs one error per three bits but triples the length of every message, so its **rate**, the fraction of transmitted bits that carry information, is $1/3$.

Richard Hamming did much better. His relay computers at Bell Labs halted whenever a parity check failed, and at weekends nobody was there to restart them. Annoyed at losing his jobs, he designed codes that repair a single error automatically, and published them in 1950.

> [!DEFINITION] Binary linear code
> Arithmetic is modulo 2, so $1 + 1 = 0$ and $-1 = 1$. An $[n,k]$ **binary linear code** $\mathcal C$ is a set of $2^k$ words in $\{0,1\}^n$ that is closed under addition. A **generator matrix** $G$ is a $k \times n$ matrix whose rows form a basis of $\mathcal C$: a message $m \in \{0,1\}^k$ is encoded as $c = mG$, and each codeword comes from exactly one message. A **parity-check matrix** $H$ is an $(n-k) \times n$ matrix with $Hc^T = 0$ exactly when $c \in \mathcal C$. The **Hamming distance** $d(x,y)$ counts the positions where $x$ and $y$ differ, the **weight** $\mathrm{wt}(x)$ counts the ones in $x$, and the **minimum distance** $d$ is the smallest distance between two different codewords.

The Hamming (7,4) code turns 4 message bits into 7. Its generator has the **systematic** form $G = [I_4 \mid A]$, so a codeword starts with the message itself and ends with $n - k = 3$ parity bits:

$$
G = \begin{pmatrix} 1&0&0&0&1&1&0\\ 0&1&0&0&1&0&1\\ 0&0&1&0&0&1&1\\ 0&0&0&1&1&1&1 \end{pmatrix}
$$

$$
H = \begin{pmatrix} 1&1&0&1&1&0&0\\ 1&0&1&1&0&1&0\\ 0&1&1&1&0&0&1 \end{pmatrix}
$$

Each row of $H$ is one parity check, and solving the three checks for the parity bits gives

$$
\begin{aligned}
p_5 &= m_1 + m_2 + m_4,\\
p_6 &= m_1 + m_3 + m_4,\\
p_7 &= m_2 + m_3 + m_4 .
\end{aligned}
$$

The product $GH^T$ is zero: every row of $G$, and by linearity every codeword, passes every check.

![Three overlapping circles labelled check 1, check 2 and check 3. The message bits sit in the overlaps: m4 in the centre where all three circles meet, m1 where checks 1 and 2 overlap, m2 where checks 1 and 3 overlap, m3 where checks 2 and 3 overlap. Each parity bit sits in the part of one circle that no other circle covers: p5 in check 1, p6 in check 2, p7 in check 3. The bits shown are those of the codeword 1011010, and below the circles each check is written as a sum that must be even.](figures/hamming-venn.svg)

*Figure 1. The Hamming (7,4) code as three circles. Each circle holds an even count of ones.*

A flipped message bit breaks the two or three circles it lies in and a flipped parity bit only its own. The seven bits give seven different patterns of broken circles, so the pattern names the bit.

**The syndrome** turns the picture into algebra. For a received word $r = c + e$, with $c$ a codeword and $e$ the error pattern, the receiver computes

$$
s = H(c+e)^T = Hc^T + He^T = He^T .
$$

The codeword drops out, so only the error affects the syndrome, and a single error in position $j$ gives column $j$ of $H$. Read as binary numbers with the top bit first, the columns are 6, 5, 3, 7, 4, 2 and 1, all different and non-zero. A non-zero syndrome therefore points at exactly one position, and decoding costs one matrix-vector product and a lookup.

> [!EXAMPLE] Encoding and correcting one error
> The message $m = (1,0,1,1)$ selects rows 1, 3 and 4 of $G$, whose sum is the codeword
> $(1,0,0,0,1,1,0) + (0,0,1,0,0,1,1) + (0,0,0,1,1,1,1) = (1,0,1,1,0,1,0)$.
> The channel flips bit 5, so the receiver gets $r = (1,0,1,1,1,1,0)$. The three checks give $1+0+0+1+1+0+0 = 1$, then $1+0+1+1+0+1+0 = 0$, then $0+0+1+1+0+0+0 = 0$, so $s = (1,0,0)^T$. That is column 5 of $H$. Flipping bit 5 back and reading the first four bits returns $(1,0,1,1)$.

The program repeats the example, tests all 16 codewords against all 7 single errors, and then tries two.

```python title="hamming74.py"
# The Hamming (7,4) code: encode, add one error, decode by the syndrome.
import itertools
import numpy as np

A = np.array([[1, 1, 0], [1, 0, 1], [0, 1, 1], [1, 1, 1]])
G = np.hstack([np.eye(4, dtype=int), A])        # 4 x 7 generator matrix
H = np.hstack([A.T, np.eye(3, dtype=int)])      # 3 x 7 parity-check matrix
COLS = [list(H[:, j]) for j in range(7)]
E = np.eye(7, dtype=int)                        # E[j] is an error in bit j+1


def decode(r):
    s = H @ r % 2                               # the syndrome
    return ((r + E[COLS.index(list(s))]) % 2 if s.any() else r)[:4]


c = np.array([1, 0, 1, 1]) @ G % 2
r = (c + E[4]) % 2                              # flip bit 5
print("G H^T is zero:", not (G @ H.T % 2).any(), " columns of H:",
      [int("".join(map(str, col)), 2) for col in COLS])
print("codeword", c, "received", r, "syndrome", H @ r % 2, "decoded", decode(r))
words = [np.array(w) @ G % 2 for w in itertools.product([0, 1], repeat=4)]
print("minimum weight of a non-zero codeword:", min(w.sum() for w in words if w.any()))
print("all 112 single errors fixed:",
      all((decode((w + e) % 2) == w[:4]).all() for w in words for e in E))
r2 = (c + E[0] + E[1]) % 2                      # two errors, bits 1 and 2
print("two errors: received", r2, "syndrome", H @ r2 % 2, "decoded", decode(r2))
```

```text output-of="hamming74"
G H^T is zero: True  columns of H: [6, 5, 3, 7, 4, 2, 1]
codeword [1 0 1 1 0 1 0] received [1 0 1 1 1 1 0] syndrome [1 0 0] decoded [1 0 1 1]
minimum weight of a non-zero codeword: 3
all 112 single errors fixed: True
two errors: received [0 1 1 1 0 1 0] syndrome [0 1 1] decoded [0 1 0 1]
```

**Distance and rate.** Every non-zero codeword has weight at least 3. The difference of two codewords is a codeword, so any two codewords differ in at least 3 places, and a word with one error stays closer to the codeword sent than to any other. In general a code with minimum distance $d$ corrects up to $\lfloor (d-1)/2 \rfloor$ errors, which is 1 here. The rate is $4/7 \approx 0.57$, against $1/3$ for repetition.

**Two errors fool the decoder.** Errors in bits 1 and 2 give the sum of columns 1 and 2 as syndrome. Every non-zero 3-bit value is a column, so this sum is always a third column, here column 3. The decoder flips bit 3, ends three bits away from the codeword sent, and returns the wrong message $(0,1,0,1)$. A non-zero syndrome says only that something went wrong.

<Quiz id="q1" />

<Quiz id="q2" />

## Why decoding a random code is hard {#syndrome-decoding}

Hamming's decoder relies on structure: the columns of $H$ are 1 to 7 in binary. Without such structure the same task becomes very hard.

> [!DEFINITION] Syndrome decoding problem
> Given a random matrix $H \in \{0,1\}^{(n-k) \times n}$, a syndrome $s \in \{0,1\}^{n-k}$ and a weight $t$, find a vector $e$ with $\mathrm{wt}(e) \le t$ and $He^T = s$.

Trying every error pattern costs $\binom{n}{t}$ guesses. In 1978 Berlekamp, McEliece and van Tilborg proved the decision version (does such an $e$ exist?) NP-complete when $H$ may be any matrix. NP-completeness is a worst-case statement about arbitrary matrices, while a cryptosystem needs hardness for the random-looking instances its key generator produces. The evidence for that average-case hardness is different: after sixty years of work, the best algorithms for random codes still take exponential time.

They descend from Eugene Prange's **information-set decoding** (ISD) of 1962. In parity-check form, one round is:

1. Guess a set of $n-k$ positions and hope that all $t$ errors lie inside it. The other $k$ positions, the **information set**, are then error-free.
2. Restrict $H$ to the guessed columns, which leaves an $(n-k) \times (n-k)$ system, and solve it for $e$ by Gaussian elimination.
3. If the solution has weight at most $t$, stop; otherwise guess again.

Seen through the generator matrix, the same round guesses $k$ error-free positions, solves a $k \times k$ system for the message, and checks that the re-encoded codeword lies within distance $t$. A guess succeeds when all $t$ errors fall among the $n-k$ chosen positions, with probability

$$
\frac{\binom{n-k}{t}}{\binom{n}{t}} = \frac{\binom{n-t}{k}}{\binom{n}{k}} .
$$

```python title="prange.py"
# Prange's information-set decoding on a random binary code (a toy for learning).
import random
from math import comb, log2

rng = random.Random(2026)
n, k, t = 60, 30, 5
H = [rng.getrandbits(n) for _ in range(n - k)]       # rows of H as n-bit integers
e = sum(1 << j for j in rng.sample(range(n), t))      # the hidden error, weight t
s = [(row & e).bit_count() % 2 for row in H]          # its syndrome H e^T


def solve(cols):           # Gauss-Jordan on the columns in cols; None if singular
    rows = [sum((H[i] >> c & 1) << j for j, c in enumerate(cols)) | s[i] << n - k
            for i in range(n - k)]
    for j in range(n - k):
        p = next((i for i in range(j, n - k) if rows[i] >> j & 1), None)
        if p is None:
            return None
        rows[j], rows[p] = rows[p], rows[j]
        rows = [r ^ rows[j] if i != j and r >> j & 1 else r for i, r in enumerate(rows)]
    return sum((rows[j] >> n - k & 1) << c for j, c in enumerate(cols))


tries, x = 0, None
while x is None or x.bit_count() > t:      # guess: all errors sit in these n-k columns
    tries, x = tries + 1, solve(rng.sample(range(n), n - k))
print("guesses:", tries, " found the hidden error:", x == e)
print(f"chance per guess C(n-k,t)/C(n,t) = {comb(n - k, t) / comb(n, t):.4f}")
print(f"mceliece348864: log2 of that chance = {log2(comb(768, 64) / comb(3488, 64)):.1f}")
```

```text output-of="prange"
guesses: 117  found the hidden error: True
chance per guess C(n-k,t)/C(n,t) = 0.0261
mceliece348864: log2 of that chance = -142.8
```

For the toy code with $n = 60$, $k = 30$ and $t = 5$ a guess holds all the errors with probability 0.0261, and a random $30 \times 30$ binary matrix is invertible with probability about 0.289, so about 133 guesses are expected; this run needed 117. For the Classic McEliece parameters of the [next section](#mceliece), $n = 3488$, $k = 2720$ and $t = 64$, the chance per guess is $2^{-142.8}$. The later variants of Stern, Dumer, MMT and BJMM cost $2^{cn}$ with a constant $c$ that depends on the rate, and sixty years of work have lowered $c$ only by small amounts.

A quantum computer gains little. Shor's algorithm needs a hidden period, and decoding has none. Grover's algorithm can search the guesses, which roughly halves the exponent of ISD (Bernstein, 2010), and later quantum algorithms improve on that only slightly. Decoding is the coding counterpart of the [shortest vector problem](/lattices#problems), and as for lattices the [quantum cost](/lattices#quantum) is about the square root of the classical one.

In papers, $[n,k,d]_q$ is a code over $\mathbb F_q$ ($q = 2$ is binary) with length $n$, $q^k$ codewords and minimum distance $d$; they also write $\mathrm{wt}(e)$ for weight, SD or SDP for syndrome decoding, QC for quasi-cyclic and DFR for decoding failure rate.

> [!DEEPER] Going deeper: what the ISD variants add
> Prange's guess must catch all $t$ errors at once. Stern (1989) allows a few errors, say $2p$, inside the information set as well: he splits it into two halves, lists the sums of $p$ columns from each half, and looks for pairs whose sums agree on a window of $\ell$ extra syndrome bits, a collision search that costs about the square root of trying all pairs. Dumer refined the split, and May, Meurer and Thomae (MMT, 2011) and Becker, Joux, May and Meurer (BJMM, 2012) let the halves overlap and cancel, which produces many more representations of the same error and finds one of them faster. Each step lowers the constant $c$ in $2^{cn}$ a little; none changes the exponential shape.

<Quiz id="q3" />

## McEliece: a decodable code in disguise {#mceliece}

Robert McEliece built a public-key system on this gap in 1978. A random code has no fast decoder, but binary **Goppa codes** have one that corrects $t$ errors. McEliece disguised a Goppa code to look random, so that only the key holder, who knows the structure, can decode.

- **Key generation.** The secret key is a Goppa code generator $G_0$ ($k \times n$, correcting $t$ errors), a random invertible $k \times k$ scrambler $S$ and a random $n \times n$ permutation matrix $P$. The public key is $G = SG_0P$.
- **Encryption.** To send $m \in \{0,1\}^k$, pick $e$ with exactly $t$ ones and send $c = mG + e$. The errors are added on purpose: without them, anyone could recover $m$ from $c = mG$ by Gaussian elimination.
- **Decryption.** Undo the permutation, decode, and undo the scrambler:

$$
\begin{aligned}
cP^{-1} &= mSG_0PP^{-1} + eP^{-1}\\
&= (mS)\,G_0 + eP^{-1}.
\end{aligned}
$$

A permutation moves the error bits but keeps their number at $t$, so the Goppa decoder removes $eP^{-1}$ and returns $mS$; multiplying by $S^{-1}$ gives $m$. An attacker sees a random-looking $[n,k]$ code and a word with $t$ errors, which is syndrome decoding again.

![Four boxes in a square. Top left, the secret key: a Goppa code G0, a scrambler S and a permutation P. An arrow labelled disguise leads right to the public key G equal to S G0 P, which looks random. An arrow labelled anyone leads down to encryption, c equals mG plus e with e of weight t. An arrow labelled ciphertext leads left to decryption: undo P, decode, undo S. An arrow labelled trapdoor leads from the secret key down to decryption.](figures/mceliece-trapdoor.svg)

*Figure 2. McEliece's trapdoor. Everyone can encrypt with the disguised code; only the holder of the disguise can decode.*

The toy below hides the Hamming (7,4) code, so $t = 1$; anyone could decode a code this small, but the steps are the real ones.

```python id="mceliece-core"
S = rng.integers(0, 2, (4, 4))
while inv2(S) is None:
    S = rng.integers(0, 2, (4, 4))       # the scrambler must be invertible
P = np.eye(7, dtype=int)[rng.permutation(7)]
G = S @ G0 @ P % 2                       # public key: looks like any [7,4] code
m, e = np.array([1, 0, 1, 1]), np.eye(7, dtype=int)[rng.integers(7)]
c = (m @ G + e) % 2                      # anyone can encrypt: add t = 1 error

y = c @ P.T % 2                          # undo P: (mS) G0 + e P^-1
s = H0 @ y % 2
y[[list(col) for col in H0.T].index(list(s))] ^= 1  # the secret code's fast decoder
print("public G rows:", ["".join(map(str, row)) for row in G])
print("ciphertext   :", "".join(map(str, c)), " error at bit", e.argmax() + 1)
print("decrypted    :", y[:4] @ inv2(S) % 2)    # mS times S^-1 is m
```

```text id="mceliece-out"
public G rows: ['0001011', '1100001', '0111001', '0011110']
ciphertext   : 0101101  error at bit 7
decrypted    : [1 0 1 1]
Niederreiter syndrome: [1 0 0]  key = SHA-256(e): deffd5e3f77d4228
mceliece348864: k = 2720, public key 261120 bytes, ciphertext 96 bytes
mceliece6688128: k = 5024, public key 1044992 bytes, ciphertext 208 bytes
```

<details><summary>Full program</summary>

```python title="mceliece_toy.py"
# Toy McEliece with the Hamming (7,4) code as the secret code (t = 1). For learning only.
import hashlib
import numpy as np

rng = np.random.default_rng(7)
A = np.array([[1, 1, 0], [1, 0, 1], [0, 1, 1], [1, 1, 1]])
G0, H0 = np.hstack([np.eye(4, dtype=int), A]), np.hstack([A.T, np.eye(3, dtype=int)])


def inv2(M):                     # inverse over GF(2) by Gauss-Jordan, None if singular
    X = np.hstack([M, np.eye(len(M), dtype=int)])
    for j in range(len(M)):
        piv = [i for i in range(j, len(M)) if X[i, j]]
        if not piv:
            return None
        X[[j, piv[0]]] = X[[piv[0], j]]
        X[(X[:, j] == 1) & (np.arange(len(M)) != j)] ^= X[j]
    return X[:, len(M):]


S = rng.integers(0, 2, (4, 4))
while inv2(S) is None:
    S = rng.integers(0, 2, (4, 4))       # the scrambler must be invertible
P = np.eye(7, dtype=int)[rng.permutation(7)]
G = S @ G0 @ P % 2                       # public key: looks like any [7,4] code
m, e = np.array([1, 0, 1, 1]), np.eye(7, dtype=int)[rng.integers(7)]
c = (m @ G + e) % 2                      # anyone can encrypt: add t = 1 error

y = c @ P.T % 2                          # undo P: (mS) G0 + e P^-1
s = H0 @ y % 2
y[[list(col) for col in H0.T].index(list(s))] ^= 1  # the secret code's fast decoder
print("public G rows:", ["".join(map(str, row)) for row in G])
print("ciphertext   :", "".join(map(str, c)), " error at bit", e.argmax() + 1)
print("decrypted    :", y[:4] @ inv2(S) % 2)    # mS times S^-1 is m
print("Niederreiter syndrome:", H0 @ P @ e % 2, " key = SHA-256(e):",
      hashlib.sha256(bytes(e)).hexdigest()[:16])
for n, gf, t in ((3488, 12, 64), (6688, 13, 128)):
    k = n - gf * t          # the Goppa code has n - k = gf * t checks
    print(f"mceliece{n}{t}: k = {k}, public key {k * (n - k) // 8} bytes, ciphertext {(n - k) // 8} bytes")
```

</details>

**Niederreiter's form.** In 1986 Harald Niederreiter proposed the dual version: the public key is a disguised parity-check matrix $H$, and a ciphertext is $He^T$ for an $e$ of weight $t$ chosen at random. The security is equivalent and the ciphertexts are shorter, only $n - k$ bits. It makes a natural KEM: the sender picks $e$, sends $He^T$, and both sides hash $e$ into the shared key. Classic McEliece uses this form, and the program's fourth line imitates it with SHA-256.

**The price is the key.** In systematic form the identity block of the public matrix is not sent, which leaves $k(n-k)$ bits. The category 1 set mceliece348864 has $n = 3488$, $k = 2720$ and $t = 64$, so its key holds $2720 \times 768 = 2{,}088{,}960$ bits, or 261,120 bytes, while a ciphertext of $768$ bits is only 96 bytes. The category 5 set mceliece6688128 has a 1,044,992-byte public key and a 208-byte ciphertext. (The [security categories](/symmetric-cryptography-under-grover#categories) compare a scheme with key search on AES.)

| KEM | Status, December 2026 | Public key (bytes) | Ciphertext (bytes) |
|---|---|---|---|
| mceliece348864 | outside the ISO/IEC 18033-2 amendment; passed over by NIST in round 4 | 261,120 | 96 |
| mceliece6688128 | in ISO/IEC 18033-2 (2026); passed over by NIST in round 4 | 1,044,992 | 208 |
| HQC-1 | chosen by NIST in March 2025 | 2,241 | 4,433 |
| HQC-5 | chosen by NIST in March 2025 | 7,237 | 14,421 |
| BIKE level 1 | passed over by NIST in round 4 | 1,541 | 1,573 |
| ML-KEM-512 | standardised in FIPS 203 | 800 | 768 |
| ML-KEM-1024 | standardised in FIPS 203 | 1,568 | 1,568 |

The megabyte key is why NIST did not standardise Classic McEliece: no TLS handshake can ship a megabyte per connection. The scheme suits keys that are delivered once and cached, such as a VPN between two fixed sites. ISO added the larger parameter sets, mceliece6688128 among them, to ISO/IEC 18033-2 in June 2026, without mceliece348864. In October 2026 the German BSI advised against Classic McEliece in new systems because of progress in cryptanalysis, although no practical attack on the recommended parameters is known.

**Four decades of attacks.** McEliece's original parameters, $n = 1024$, $k = 524$ and $t = 50$, fell in 2008 to an improved ISD by Bernstein, Lange and Peters: roughly 1400 days for a single four-core machine, or close to a week spread over 200 of them. The parameters had become too small, as RSA-512 did, while the scheme stood. Attacks on the hidden Goppa structure failed for four decades; in 2026 they recovered keys of toy-sized Goppa codes, but none at published sizes. Confidence in McEliece rests on this long record of failed attacks on generic decoding.

<Quiz id="q4" />

## HQC and BIKE, the compact codes {#hqc-bike}

A random matrix needs all its bits written down. Symmetry shrinks it. In a **circulant** block each row is the previous row shifted one place to the right, with the last bit wrapping round to the front, so the first row determines the block: $n$ bits instead of $n^2$. The first row $1101$, for example, gives the rows $1101$, $1110$, $0111$ and $1011$. A **quasi-cyclic** (QC) code has a parity-check matrix made of circulant blocks. Algebraically, a circulant block is multiplication by a fixed polynomial in the ring $\mathbb F_2[x]/(x^n - 1)$, because multiplying by $x$ rotates the coefficients by one place.

**BIKE** uses QC codes with a moderate-density parity-check (MDPC) matrix and decodes them with a probabilistic **bit-flipping** decoder, which repeatedly flips the bits that take part in the most failed checks. Now and then such a decoder gives up, and how often it does, its decoding failure rate (DFR), has to stay below $2^{-128}$. As in the [reaction attack on ML-KEM](/ml-kem-fo-transform-and-hybrids#attack), an attacker who submits crafted ciphertexts and watches which fail learns about the secret key. Bounding BIKE's DFR rigorously turned out to be hard, and that was one reason NIST did not select it.

**HQC** is built another way. Breaking it means decoding a random QC code, and its correctness comes from a second, public code (a Reed-Muller code concatenated with a Reed-Solomon code) whose failure rate can be computed by a formula. In the ring $\mathcal R = \mathbb F_2[x]/(x^n-1)$, with $x, y, r_1, r_2, e$ sparse (few ones) and $h$ random:

- secret key $(x, y)$, public key $(h,\ s = x + hy)$;
- a message $m$, encoded with the public code's generator $G$, is encrypted as $u = r_1 + hr_2$ and $v = mG + sr_2 + e$;
- decryption computes

$$
\begin{aligned}
v - uy &= mG + (x + hy)r_2 + e\\
&\quad - (r_1 + hr_2)y\\
&= mG + (xr_2 - r_1y + e).
\end{aligned}
$$

The bracket is a sum of products of sparse vectors, so it has low weight, and the public code's decoder strips it off. The pattern is that of [learning with errors](/learning-with-errors), with $\mathbb F_2[x]/(x^n-1)$ in place of $\mathbb Z_q[x]/(x^n+1)$ and low Hamming weight in place of small coefficients.

A toy version with $n = 251$, sparse vectors of weight 5, and a public code that repeats each of 8 message bits 31 times decrypted 1000 random messages without a failure. Its noise term can have weight at most $2 \cdot 5^2 + 5 = 55$; the heaviest one seen had weight 53, which is spread over the 8 blocks and never reaches the 16 errors needed to outvote one block.

<details><summary>Full program: a toy with HQC's structure</summary>

```python title="hqc_toy.py"
# The structure of HQC in F2[x]/(x^n - 1), with a repetition code as the public code.
# A toy for learning: real HQC uses a Reed-Muller and Reed-Solomon code and n = 17669.
import numpy as np

n, w, REP, BITS = 251, 5, 31, 8          # ring size, weight of sparse vectors, code shape
rng = np.random.default_rng(1)


def sparse():                            # a random vector with exactly w ones
    v = np.zeros(n, dtype=int)
    v[rng.choice(n, w, replace=False)] = 1
    return v


def mul(a, b):                           # a*b in the ring: x^i * b is b rotated by i places
    return sum(np.roll(b, i) for i in np.flatnonzero(a)) % 2


def encode(m):                           # the public code: each bit 31 times, then zeros
    return np.concatenate([np.repeat(m, REP), np.zeros(n - REP * BITS, dtype=int)])


def decode(word):                        # majority vote in each block of 31
    return (word[:REP * BITS].reshape(BITS, REP).sum(axis=1) > REP // 2).astype(int)


h, x, y = rng.integers(0, 2, n), sparse(), sparse()
s = (x + mul(y, h)) % 2                  # public key (h, s); secret key (x, y)
fails, worst = 0, 0
for trial in range(1000):
    m = rng.integers(0, 2, BITS)
    r1, r2, e = sparse(), sparse(), sparse()
    u = (r1 + mul(r2, h)) % 2            # ciphertext (u, v)
    v = (encode(m) + mul(r2, s) + e) % 2
    noisy = (v + mul(y, u)) % 2          # v - u*y = mG + (x*r2 - r1*y + e); minus is plus mod 2
    worst = max(worst, int(((noisy + encode(m)) % 2).sum()))
    fails += not np.array_equal(decode(noisy), m)
print("weight bound 2w^2 + w =", 2 * w * w + w, " heaviest noise seen =", worst)
print("decryption failures in 1000 messages:", fails)
```

```text output-of="hqc_toy"
weight bound 2w^2 + w = 55  heaviest noise seen = 53
decryption failures in 1000 messages: 0
```

</details>

NIST selected HQC on 11 March 2025 as its second KEM standard, a backup to ML-KEM that rests on a different problem. As of December 2026 there is no draft standard and no FIPS number yet. HQC-1's ciphertext of 4,433 bytes is about 5.8 times that of ML-KEM-512, and HQC is slower. Its value is insurance against a structural attack on module lattices.

<Quiz id="q5" />

## Isogenies and their graphs {#isogenies}

Isogeny cryptography starts from [elliptic curves](/elliptic-curves) $E: y^2 = x^3 + ax + b$ over a finite field, whose points form a group. Where ECDH computes inside one curve, isogeny schemes move between curves.

> [!DEFINITION] Isogeny
> An **isogeny** $\varphi: E \to E'$ is a map between elliptic curves given by rational functions that is also a group homomorphism: $\varphi(P + Q) = \varphi(P) + \varphi(Q)$. Its kernel, the set of points sent to the point at infinity, is finite, and for the isogenies used here the **degree** of $\varphi$ is the size of its kernel.

In 1971 Jacques Vélu gave formulas that turn any finite subgroup $K$ of $E$ into an isogeny $E \to E/K$ with kernel $K$. Choosing a secret subgroup is therefore the same as choosing a secret isogeny. Curves are compared through the **j-invariant** $j = 1728 \cdot 4a^3/(4a^3 + 27b^2)$, a single field element that two curves share exactly when they are isomorphic (over an extension of the field).

The curves used are **supersingular**. Every supersingular curve in characteristic $p$ is isomorphic to one defined over $\mathbb F_{p^2}$, and there are about $p/12$ of them up to isomorphism. In the **$\ell$-isogeny graph** each supersingular j-invariant is a vertex and each isogeny of degree $\ell$ is an edge. Every vertex has exactly $\ell + 1$ edges counted with multiplicity, one for each subgroup of order $\ell$, and only a few vertices have loops or repeated edges.

The program builds the whole 2-isogeny graph for the toy prime $p = 431 = 2^4 \cdot 3^3 - 1$. Two j-invariants $j$ and $j'$ are joined by a 2-isogeny exactly when $\Phi_2(j, j') = 0$, where $\Phi_2$ is the classical modular polynomial of level 2. The function `neighbours(j)` in the full program finds the roots of $\Phi_2(j, Y)$ by trying all $431^2$ elements of $\mathbb F_{p^2}$.

```python id="isogeny-core"
start = (1728 % p, 0)                            # j = 1728: the curve y^2 = x^3 + x
graph, todo = {start: neighbours(start)}, deque([start])
while todo:
    for nb in graph[todo.popleft()]:
        if nb not in graph:
            graph[nb] = neighbours(nb)
            todo.append(nb)
print("vertices:", len(graph), " p // 12 =", p // 12)
print("edges per vertex:", Counter(len(v) for v in graph.values()))
print("vertices with a loop or a double edge:",
      sum(1 for j, v in graph.items() if j in v or len(set(v)) < 3))
print("j-invariants in F_p:", sum(1 for j in graph if j[1] == 0))
```

```text id="isogeny-out"
vertices: 37  p // 12 = 35
edges per vertex: Counter({3: 37})
vertices with a loop or a double edge: 5
j-invariants in F_p: 21
vertices at distance 0, 1, 2, ...: [(0, 1), (1, 1), (2, 2), (3, 4), (4, 6), (5, 10), (6, 8), (7, 5)]
largest eigenvalue 3.000, next 2.773, Ramanujan bound 2*sqrt(2) = 2.828
```

<details><summary>Full program</summary>

```python title="isogeny_graph.py"
# The supersingular 2-isogeny graph for p = 431 = 2^4 * 3^3 - 1, built with the modular
# polynomial Phi_2. Elements of F_{p^2} are a + b*i with i^2 = -1 (fine since p = 3 mod 4).
from collections import Counter, deque
import numpy as np

p = 431
A, B = np.divmod(np.arange(p * p), p)            # every element a + b*i of F_{p^2}


def mul(x, y):                                   # (a + b i)(c + d i) for pairs or arrays
    return ((x[0] * y[0] - x[1] * y[1]) % p, (x[0] * y[1] + x[1] * y[0]) % p)


def lin(*terms):                                 # sum of integer * element, reduced mod p
    return tuple(sum(c * v[t] for c, v in terms) % p for t in (0, 1))


def neighbours(j):                               # roots Y of Phi_2(j, Y), with multiplicity
    one, j2 = (1, 0), mul(j, j)
    c2 = lin((-1, j2), (1488, j), (-162000, one))
    c1 = lin((1488, j2), (40773375, j), (8748000000, one))
    c0 = lin((1, mul(j2, j)), (-162000, j2), (8748000000, j), (-157464000000000, one))
    Y = (A, B)
    Y2 = mul(Y, Y)
    f = lin((1, mul(Y2, Y)), (1, mul(c2, Y2)), (1, mul(c1, Y)), (1, (c0[0] + 0 * A, c0[1] + 0 * A)))
    roots = [(int(a), int(b)) for a, b in zip(A[(f[0] == 0) & (f[1] == 0)], B[(f[0] == 0) & (f[1] == 0)])]
    if len(roots) == 2:                          # one root is double: the roots add up to -c2
        r, q = roots
        roots.append(r if lin((2, r), (1, q)) == lin((-1, c2)) else q)
    return roots * (3 // len(roots))


start = (1728 % p, 0)                            # j = 1728: the curve y^2 = x^3 + x
graph, todo = {start: neighbours(start)}, deque([start])
while todo:
    for nb in graph[todo.popleft()]:
        if nb not in graph:
            graph[nb] = neighbours(nb)
            todo.append(nb)
print("vertices:", len(graph), " p // 12 =", p // 12)
print("edges per vertex:", Counter(len(v) for v in graph.values()))
print("vertices with a loop or a double edge:",
      sum(1 for j, v in graph.items() if j in v or len(set(v)) < 3))
print("j-invariants in F_p:", sum(1 for j in graph if j[1] == 0))
dist, todo = {start: 0}, deque([start])          # breadth-first distances from j = 1728
while todo:
    j = todo.popleft()
    for nb in graph[j]:
        if nb not in dist:
            dist[nb] = dist[j] + 1
            todo.append(nb)
print("vertices at distance 0, 1, 2, ...:", sorted(Counter(dist.values()).items()))
idx = {j: i for i, j in enumerate(graph)}
M = np.zeros((len(graph), len(graph)))
for j, v in graph.items():
    for nb in v:
        M[idx[j], idx[nb]] += 1
ev = sorted(abs(np.linalg.eigvals(M)), reverse=True)
print(f"largest eigenvalue {ev[0]:.3f}, next {ev[1]:.3f}, Ramanujan bound 2*sqrt(2) = {2 * 2 ** 0.5:.3f}")
```

</details>

The graph has 37 vertices, close to $431/12 \approx 35.9$ (for $p \bmod 12 = 11$ the exact count is $\lfloor p/12 \rfloor + 2$). Every vertex has $2 + 1 = 3$ edges, only 5 have a loop or a double edge, and from the corner vertex $j = 1728$ every vertex is at most 7 steps away.

The last line explains why so few steps suffice. Supersingular isogeny graphs are **Ramanujan expanders**: apart from the largest eigenvalue $\ell + 1$ of the adjacency matrix, every eigenvalue has absolute value at most $2\sqrt{\ell}$, and here the next one is 2.773, below $2\sqrt 2 \approx 2.828$. A random walk on an expander forgets its start quickly; at cryptographic sizes a walk of a few hundred steps ends essentially at random among the $p/12$ vertices.

![A fragment of a 2-isogeny graph with eleven vertices labelled j0 to j10. Vertex j0 in the middle has three neighbours j1, j2 and j3, and each of those has further neighbours. The edges from j0 to j3, j3 to j8 and j8 to j9 are drawn thick and coloured: a secret walk of length 3 from j0 to j9. Vertices at the rim have short dashed stubs showing edges that leave the picture.](figures/isogeny-walk.svg)

*Figure 3. Part of a 2-isogeny graph. A secret walk of three steps leads from j0 to j9; every vertex has three edges, and the rim looks sparser only because the picture is cropped.*

The hard problem is **path finding**: given two supersingular curves, find an isogeny between them, a path like the one in Figure 3. The best classical algorithm, a meet-in-the-middle search, costs about $\sqrt p$ steps (about $p^{1/4}$ for some variants), and quantum computers gain only a Grover-style speed-up. For generic supersingular curves the problem still stands.

## SIDH and the fall of SIKE {#sidh}

Jao and De Feo turned isogeny walks into a key exchange in 2011, Supersingular Isogeny Diffie-Hellman (SIDH).

1. **Setup.** A prime $p = 2^a 3^b - 1$, a starting curve $E_0$, points $P_A, Q_A$ of order $2^a$ and points $P_B, Q_B$ of order $3^b$, all public. Points of finite order like these are called torsion points, and where an isogeny sends them are its torsion images.
2. **Alice** picks a secret $s_A$ and computes $\varphi_A: E_0 \to E_A = E_0/\langle P_A + [s_A]Q_A\rangle$, an isogeny of degree $2^a$, which is a walk of $a$ steps in the 2-isogeny graph. **Bob** does the same with $3^b$ and walks $b$ steps in the 3-isogeny graph.
3. **The obstacle.** Alice's kernel is a subgroup of $E_0$, so it means nothing on Bob's curve $E_B$. Unlike exponentiation in Diffie-Hellman, the two secret operations do not commute by themselves.
4. **The fix.** Each side publishes where its isogeny sends the other side's points. Alice sends $E_A$ with $\varphi_A(P_B), \varphi_A(Q_B)$; Bob sends $E_B$ with $\varphi_B(P_A), \varphi_B(Q_A)$.
5. **The shared secret.** Alice computes $E_B/\langle \varphi_B(P_A) + [s_A]\varphi_B(Q_A)\rangle$ and Bob computes $E_A/\langle \varphi_A(P_B) + [s_B]\varphi_A(Q_B)\rangle$. Both reach curves with the same j-invariant, which is the shared secret.

With the toy prime $431 = 2^4 \cdot 3^3 - 1$, Alice would walk 4 steps in the graph of the previous section and Bob 3 steps in the 3-isogeny graph.

![A square of four curves. E0 at the top left, EA at the top right, EB at the bottom left and EAB at the bottom right. A solid arrow from E0 to EA is Alice's isogeny of degree 2 to the a; a solid arrow from E0 down to EB is Bob's isogeny of degree 3 to the b. A dashed arrow from EA down to EAB is Bob's walk repeated with the images of PB and QB that Alice published; a dashed arrow from EB to EAB is Alice's walk repeated with the images of PA and QA that Bob published. A line below says that both reach the same j-invariant.](figures/sidh-square.svg)

*Figure 4. The SIDH square. The torsion images are what let each side repeat its walk from the other side's curve.*

**SIKE**, the KEM built on SIDH, reached round 4 of the NIST process with the smallest keys of any candidate: a 330-byte public key and a 346-byte ciphertext at category 1.

**The attack.** A July 2022 preprint by Wouter Castryck and Thomas Decru recovered SIKE's category 1 key in about an hour on one core and its category 5 key in under a day; the published version needs about ten minutes for category 1. Within weeks Maino, Martindale and coauthors, and independently Damien Robert, generalised it, and Robert's version runs in polynomial time for every parameter choice.

The tool was a 1997 theorem of Ernst Kani about products of two elliptic curves. It lets an attacker who knows how a secret isogeny acts on torsion points build a larger isogeny between such products, and that isogeny splits into two pieces exactly when a guess about the secret is right. SIDH publishes exactly that torsion action. The attack guesses the first steps of Alice's walk, builds the Kani isogeny from the published torsion images, and tests whether it splits. A handful of tests fix each step, and $a$ steps reveal the walk.

> [!DEEPER] Going deeper: the shape of Kani's theorem
> An abelian surface is a two-dimensional relative of an elliptic curve, and the product $E \times E'$ of two curves is one. Kani studied when an isogeny between such surfaces, $E \times E' \to E'' \times E'''$, is itself a product of two elliptic-curve isogenies. Roughly: given an isogeny of degree $N$ and a suitable split $N = d_1 + d_2$, the action on torsion points defines an isogeny of surfaces, and it splits exactly when the data used to build it are consistent with the guess. Robert's version embeds any isogeny with known torsion images into a higher-dimensional one that can be evaluated directly, which is why it needs no guessing and runs in polynomial time.

The attack solved path finding together with the torsion information that SIDH published to make the protocol work, a different problem from bare path finding. SIDH had been studied for 11 years and survived three NIST rounds, and the break used algebraic geometry that few cryptographers knew. It was public at once, as an ePrint preprint with a Magma script, and the SIKE team confirmed it within days.

The process worked. The competition was open, the attack was published, and the assumptions were diverse enough that nothing deployed relied on SIKE alone. The same reasoning led NIST to add HQC as a backup on a different problem. For designers the lesson is that everything a scheme publishes is attack surface: NTRUSign's signatures [leaked its secret lattice](/lattice-signatures-from-schnorr), and the section on oil and vinegar shows Rainbow's layers doing the same.

Isogenies themselves were not broken. The attack needs the torsion images, and only SIDH-style schemes publish them.

## The isogeny schemes that survived {#csidh-sqisign}

**CSIDH** (Castryck, Lange, Martindale, Panny and Renes, 2018) works with supersingular curves defined over $\mathbb F_p$ rather than $\mathbb F_{p^2}$. On those curves a commutative group of ideal classes acts, and commutativity is exactly what SIDH lacked:

$$
[\mathfrak a]\,[\mathfrak b]\,E = [\mathfrak b]\,[\mathfrak a]\,E .
$$

Alice publishes $[\mathfrak a]E_0$, Bob publishes $[\mathfrak b]E_0$, and both compute $[\mathfrak a][\mathfrak b]E_0$, with no torsion images. CSIDH-512 has 64-byte public keys, and one key exchange takes from milliseconds to seconds depending on the implementation. Its quantum weakness is of another kind: a commutative group action turns key recovery into a hidden-shift problem, which [Kuperberg's algorithm](/lattices#quantum) solves in subexponential time $2^{O(\sqrt{\log p})}$. That is slower than Shor's polynomial time yet fast enough to leave the quantum security of CSIDH-512 in dispute: published estimates differ by tens of bits.

**SQIsign** builds signatures from the Deuring correspondence, which pairs each supersingular curve with a maximal order of a quaternion algebra. A signer who knows the endomorphism ring of the public curve can translate isogeny problems into quaternion algebra and solve them there. Its signatures are about 150 bytes and its public keys under 100 bytes, the smallest combined size among the round-2 candidates of NIST's additional signature process, though signing is slow. It publishes no torsion images and is unaffected by the attack on SIDH. SQIsign entered round 2 in October 2024 and round 3 in May 2026.

<Quiz id="q6" />

## Oil, vinegar and the fall of Rainbow {#multivariate}

Multivariate cryptography rests on the **MQ problem**: take $m$ quadratic polynomials $p_1, \dots, p_m$ in $n$ unknowns with coefficients in a small finite field $\mathbb F_q$, and targets $y_1, \dots, y_m$; the task is to find one $z$ with $p_i(z) = y_i$ for every $i$. MQ is NP-hard, and the best algorithms for random systems, such as Gröbner bases and XL, take exponential time.

The **Unbalanced Oil and Vinegar** (UOV) signature of 1999 builds a trapdoor into such a system. The variables are split into $v$ vinegar and $o$ oil variables with $v > o$, and the secret polynomials contain no term that multiplies two oil variables. Once the signer fixes the vinegar variables, every remaining term is linear in the oil, and Gaussian elimination solves the system. The public key is the secret polynomials composed with a secret invertible linear map $T$ that mixes all the variables, which hides which ones are oil. To sign, the signer picks random vinegar values, solves for the oil, and maps the result back through $T^{-1}$. To verify, anyone substitutes the signature into the public polynomials and compares with the target.

A toy over $\mathbb F_{31}$ with four vinegar and two oil variables signs the target $(7,19)$; the public polynomials give exactly that target at the signature and miss it at a random vector. The oil-times-oil coefficients are zero in the secret polynomials but look random in the public ones, which is how the real scheme hides which variables to fix; at six variables an attacker could simply try every choice.

<details><summary>Full program: a toy UOV signature</summary>

```python title="uov_toy.py"
# Unbalanced oil and vinegar over F_31 with 4 vinegar and 2 oil variables. For learning only.
import numpy as np

q, v, o = 31, 4, 2
N = v + o
rng = np.random.default_rng(5)


def solve(M, b):                       # solve M x = b mod q by Gauss-Jordan; None if singular
    X = np.hstack([M % q, (b % q)[:, None]])
    for j in range(len(M)):
        piv = [i for i in range(j, len(M)) if X[i, j]]
        if not piv:
            return None
        X[[j, piv[0]]] = X[[piv[0], j]]
        X[j] = X[j] * pow(int(X[j, j]), -1, q) % q
        X = (X - np.outer(X[:, j], X[j]) * (np.arange(len(M)) != j)[:, None]) % q
    return X[:, -1]


Q = rng.integers(0, q, (o, N, N))      # secret central map: f_k(x) = x^T Q_k x
Q[:, v:, v:] = 0                       # no oil-times-oil terms
T = rng.integers(0, q, (N, N))         # secret mixing map (invertible with high probability)
Pub = np.einsum("ai,kab,bj->kij", T, Q, T) % q   # public map: p_k(z) = f_k(T z)


def sign(target):
    while True:
        xv = rng.integers(0, q, v)     # choose the vinegar values at random
        lin = np.array([xv @ (Qk[:v, v:] + Qk[v:, :v].T) for Qk in Q]) % q
        const = np.array([xv @ Qk[:v, :v] @ xv for Qk in Q]) % q
        xo = solve(lin, target - const)  # the oil values solve a linear system
        if xo is not None:
            return solve(T, np.concatenate([xv, xo]))   # z with T z = x


def public(z):
    return np.array([z @ Pk @ z for Pk in Pub]) % q


y = np.array([7, 19])
z = sign(y)
print("signature z      :", z, " p(z) =", public(z), " target", y)
print("random z accepted:", np.array_equal(public(rng.integers(0, q, N)), y))
print("oil-oil block of Q_1 :", Q[0, v:, v:].ravel(), " of public P_1:", Pub[0, v:, v:].ravel())
```

```text output-of="uov_toy"
signature z      : [15  2 18  4  7 20]  p(z) = [ 7 19]  target [ 7 19]
random z accepted: False
oil-oil block of Q_1 : [0 0 0 0]  of public P_1: [21 27  5  6]
```

</details>

UOV signatures are about 100 bytes, while public keys run from tens to hundreds of kilobytes. UOV itself has stood since 1999, even though some parameter sets proposed for it in the NIST process were broken.

**Rainbow** (2005) piled UOV layers on top of one another for smaller keys and reached the NIST round 3 finals. In February 2022 Ward Beullens used the differential of the public map, $D(a, b) = P(a + b) - P(a) - P(b)$, to expose the layers, and recovered a category 1 Rainbow key with round-2 parameters in about 53 hours on a laptop; the round-3 parameters were expected to take about $2^8$ times longer. Combined with the rectangular MinRank attack, his method also lowered the cost for the larger sets. Plain UOV, with a single layer, is unaffected. Round 3 of NIST's additional signature process includes UOV, MAYO, QR-UOV and SNOVA, and later attacks have removed some parameter sets of UOV, MAYO and SNOVA from consideration.

## Comparing the families {#families}

Sizes are in bytes at category 1; they are approximate and drift between specification versions. UOV's key is the compressed form, which uncompressed takes 278,432 bytes, and ISO's 2026 standard covers only the larger McEliece sets.

| Scheme | Kind | Rests on | Public key | Ciphertext or signature | Status, December 2026 |
|---|---|---|---|---|---|
| ML-KEM-512 | KEM | MLWE | 800 | 768 | FIPS 203 |
| ML-DSA-44 | signature | MLWE and MSIS | 1,312 | 2,420 | FIPS 204 |
| FN-DSA-512 | signature | NTRU lattices, SIS | 897 | 666 | FIPS 206 pending |
| SLH-DSA-128s | signature | hash functions | 32 | 7,856 | FIPS 205 |
| HQC-1 | KEM | decoding random QC codes | 2,241 | 4,433 | chosen 2025 |
| Classic McEliece | KEM | decoding disguised Goppa codes | 261,120 | 96 | ISO 2026 |
| BIKE | KEM | decoding QC-MDPC codes | 1,541 | 1,573 | passed over |
| SIKE | KEM | SIDH with torsion images | 330 | 346 | broken 2022 |
| CSIDH-512 | key exchange | commutative group action | 64 | 64 | research |
| SQIsign | signature | endomorphism rings | 65 | 148 | round 3 |
| Rainbow | signature | layered oil and vinegar | 161,600 | 66 | broken 2022 |
| UOV | signature | oil and vinegar, MQ | 43,576 | 128 | round 3 |

Two patterns stand out. The survivors rest on problems with little structure: random lattices, random codes, hash functions and random-looking quadratic systems. The casualties added structure for efficiency, torsion images in SIKE and layers in Rainbow, and they fell to mathematics from outside the usual cryptographic toolkit.

The standards hedge accordingly. NIST has two KEMs on different problems (ML-KEM and HQC) and three signature schemes over lattices and hashes (ML-DSA, FN-DSA and SLH-DSA), and deployments combine a post-quantum KEM with classical elliptic curves in [hybrid key exchange](/ml-kem-fo-transform-and-hybrids#hybrid).

<Quiz id="q7" />

## A last exercise: a key for twenty years {#exercise}

A sensor installed in 2027 must serve 20 years without a firmware update. At manufacture it stores a server's public key in 2 MB of flash and uses it now and then to receive a fresh key; messages are rare, so bandwidth does not matter. Which KEM or combination of KEMs should it use, and at what cost?

> [!SOLUTION] Show solution
> 1. **Look at the age of each assumption.** The device must stay secure until 2047. Decoding random-looking Goppa codes has resisted attack since 1978, which is 48 years by 2026. Module lattices have a shorter record, and HQC's problem sits in between but has no FIPS standard yet.
> 2. **Check storage.** The mceliece6688128 public key is 1,044,992 bytes, about half of the 2 MB flash. Its 208-byte ciphertexts are the smallest in the table, which suits rare messages.
> 3. **Hedge.** Combine Classic McEliece with ML-KEM-1024 (and, during the transition, with an elliptic-curve exchange) in a hybrid, so an attacker has to break every component. An ML-KEM-1024 key adds only 1,568 bytes.
> 4. **Weigh the warning.** The BSI advice of October 2026 argues against Classic McEliece in new systems, and the toy-scale Goppa attacks of 2026 are a reason to watch the literature. In a hybrid that advice costs little, because ML-KEM still protects the device if McEliece weakens. A device that can never be updated benefits from that diversity more than from any single choice.

The next chapter, [how to read a PQC paper](/reading-a-pqc-paper-notation-and-games), turns to the papers where attacks like these first appear: their anatomy, their notation, and the security games behind their theorems.

## Sources {#sources}

- Hamming, "Error Detecting and Error Correcting Codes", *Bell System Technical Journal*, 1950.
- Prange, "The Use of Information Sets in Decoding Cyclic Codes", *IRE Trans. Information Theory*, 1962.
- Berlekamp, McEliece and van Tilborg, "On the Inherent Intractability of Certain Coding Problems", *IEEE Trans. Information Theory*, 1978.
- McEliece, "A Public-Key Cryptosystem Based on Algebraic Coding Theory", JPL DSN Progress Report, 1978.
- Niederreiter, "Knapsack-Type Cryptosystems and Algebraic Coding Theory", 1986.
- Bernstein, Lange and Peters, "Attacking and Defending the McEliece Cryptosystem", PQCrypto 2008.
- Bernstein, "Grover vs. McEliece", PQCrypto 2010.
- The Classic McEliece, HQC (22 August 2025), BIKE, SIKE and SQIsign specifications.
- NIST IR 8545, status report on the fourth round, March 2025; NIST FIPS 203, 2024.
- Vélu, "Isogénies entre courbes elliptiques", *C. R. Acad. Sci. Paris*, 1971.
- Jao and De Feo, "Towards Quantum-Resistant Cryptosystems from Supersingular Elliptic Curve Isogenies", PQCrypto 2011.
- Castryck and Decru, "An Efficient Key Recovery Attack on SIDH", EUROCRYPT 2023; Maino, Martindale, Panny, Pope and Wesolowski, "A Direct Key Recovery Attack on SIDH", and Robert, "Breaking SIDH in Polynomial Time", EUROCRYPT 2023.
- Kani, "The Number of Curves of Genus Two with Elliptic Differentials", *J. reine angew. Math.*, 1997.
- Castryck, Lange, Martindale, Panny and Renes, "CSIDH: An Efficient Post-Quantum Commutative Group Action", ASIACRYPT 2018.
- Kipnis, Patarin and Goubin, "Unbalanced Oil and Vinegar Signature Schemes", EUROCRYPT 1999.
- Beullens, "Breaking Rainbow Takes a Weekend on a Laptop", CRYPTO 2022.
