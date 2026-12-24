---
title: "ML-KEM: The Fujisaki-Okamoto Transform, Parameters and Hybrid TLS"
slug: "ml-kem-fo-transform-and-hybrids"
date: "2026-12-24"
updated: "2026-12-24"
description: "Why K-PKE falls to an attacker who can submit ciphertexts, how the Fujisaki-Okamoto transform with implicit rejection turns it into ML-KEM, where the key and ciphertext sizes come from, what implementations must keep constant time, and how browsers combine ML-KEM-768 with X25519 in TLS 1.3."
tags: [quantum-computing, post-quantum, ml-kem, kyber, fujisaki-okamoto, ind-cca, kyberslash, tls, hybrid-key-exchange]
series: "quantum-computing"
series_order: 34
teaches: [qc-chosen-ciphertext-attack-on-k-pke, qc-fujisaki-okamoto-transform, qc-ml-kem, qc-implicit-rejection, qc-ml-kem-parameter-sets, qc-kyberslash, qc-hybrid-key-exchange]
mentions: [k-pke, decryption-failure, constant-time-programming, x25519, hkdf, known-answer-tests]
prerequisites: [from-regev-to-ml-kem, learning-with-errors]
merged_from: []
---

The [previous chapter](/from-regev-to-ml-kem) built K-PKE, the lattice encryption scheme inside ML-KEM, and proved that it decrypts correctly. FIPS 203, the standard NIST published in August 2024, forbids using K-PKE on its own. This chapter shows why: a server willing to decrypt any ciphertext it receives gives up its entire secret key after only a few queries. It then builds ML-KEM proper with the Fujisaki-Okamoto transform, derives the sizes of all three parameter sets, looks at the places where implementations have leaked, and ends with the hybrid exchange that browsers run today. In late 2026 about 73% of the human HTTPS connections to Cloudflare use ML-KEM inside such a hybrid, although no quantum computer large enough to threaten classical key exchange exists yet.

The programs in this chapter are written for learning. They are slow and not constant time, and real systems use a vetted library.

**Prerequisites:** [From Regev to ML-KEM](/from-regev-to-ml-kem) for K-PKE, compression and the toy instance; [security games](/security-games) and [indistinguishability](/indistinguishability-and-unforgeability) for IND-CPA and IND-CCA; [key encapsulation](/man-in-the-middle-kems-and-forward-secrecy) and [Diffie-Hellman](/diffie-hellman-and-ecdh) for what a KEM and X25519 do; [what Shor breaks](/what-shor-breaks) and [harvest now, decrypt later](/harvest-now-decrypt-later) for why any of this is urgent.

## The attacker who can ask questions {#cca}

The security argument for K-PKE says that the ciphertext reveals nothing about the message to someone who only watches. That is IND-CPA security: an attacker who sees the public key and a challenge ciphertext cannot tell which of two messages of its choice is inside. The learning-with-errors assumption gives exactly this guarantee.

A key-encapsulation mechanism is used differently. A server publishes its encapsulation key, and anyone on the internet may send it a ciphertext. The server decapsulates, derives a session key and then behaves in some way: the handshake continues, or fails, or the next message decrypts correctly or does not. Each of these reactions depends on what decryption produced.

> [!DEFINITION] Decryption oracle and IND-CCA
> A **decryption oracle** is any party that decrypts ciphertexts chosen by an attacker and lets the result influence what it does next. A scheme is **IND-CCA secure** if the attacker still cannot tell which message is inside the challenge ciphertext when it may ask for the decryption of every ciphertext except the challenge itself.

IND-CPA promises nothing in this setting. K-PKE is also **malleable**: in the [last exercise of the previous chapter](/from-regev-to-ml-kem#exercise), changing one coefficient of the ciphertext flipped one chosen message bit without any knowledge of the key. Adding a constant to $v$ moves every coefficient of $w$ by that constant, so the attacker controls the decrypted bits in a predictable way. Malleability plus an oracle is the recipe for the attack in the next section.

The attack does not contradict the IND-CPA proof. The proof covers an attacker who only watches, and this attacker also talks to the server, so it lies outside the model the proof was written for.

<Quiz id="q1" />

## Reading the secret through the oracle {#attack}

Recall how K-PKE decrypts. It decompresses the ciphertext into a vector $u'$ of $k$ polynomials and one polynomial $v'$, computes $w = v' - s^{T} u'$, and returns $\mathrm{Compress}_1(w)$, one bit per coefficient. An honest $u'$ and $v'$ make $w$ equal to the message bits times $\lceil q/2 \rfloor$ plus a little noise. A forged ciphertext can make $w$ anything the attacker likes, as a function of $s$.

The forgery is simple. In $u'$, make polynomial $i$ the constant $c$ and every other polynomial zero. In $v'$, make every coefficient equal to the same constant $h$. Then $s^{T} u' = c\, s_i$, and coefficient $j$ of $w$ is

$$
\begin{aligned}
w_j &= h - c\, s_{i,j} \pmod q,\\
j &= 0, 1, \dots, 255 .
\end{aligned}
$$

The oracle answers with $\mathrm{Compress}_1(w_j)$ for all 256 coefficients at once, and each bit says whether $h - c\, s_{i,j}$ lies in the middle region of $\mathbb{Z}_q$, the values nearer $q/2$ than 0. A secret coefficient is drawn from the centred binomial distribution and takes only the $2\eta_1 + 1$ values from $-\eta_1$ to $\eta_1$, so a small number of carefully chosen pairs $(c, h)$ tell them apart.

### A toy run with q = 17 {#toy-attack}

Take the toy instance of the previous chapter: $q = 17$, $n = 4$, $k = 1$, secret coefficients in $\{-1, 0, 1\}$. Here $\mathrm{Compress}_1$ returns 1 exactly on $\{5, 6, \dots, 12\}$. The attacker chooses $c = 4$, so the three candidates for $c\, s_{j}$ are $-4$, $0$ and $4$.

- With $h = 6$, the three candidates give $w = 10, 6, 2$ for $s = -1, 0, 1$, and the bits are $1, 1, 0$.
- With $h = 9$, they give $w = 13, 9, 5$, and the bits are $0, 1, 1$.

The pairs of answers are $(1, 0)$ for $s = -1$, $(1, 1)$ for $s = 0$ and $(0, 1)$ for $s = 1$. They are all different, so two queries reveal every coefficient of $s$.

![The numbers 0 to 16 drawn as two rows of cells, one row for the query h = 6 and one for h = 9. Cells 5 to 12 are shaded as the region where Compress_1 returns 1. In the first row the values 10, 6 and 2 are marked for s = -1, 0 and 1; the first two fall in the shaded region and 2 does not. In the second row the values 13, 9 and 5 are marked; 9 and 5 are shaded and 13 is not. On the right, the resulting answer bits are listed for each s.](figures/attack-toy.svg)

*Figure 1. Two forged ciphertexts against the toy scheme. Each query shifts the three candidates, and the shaded region turns each candidate into one answer bit.*

The program plays both sides. The oracle holds the secret $s = [0, 0, 1, -1]$ from the previous chapter; the attacker sends the two ciphertexts, builds the table of answer patterns from the public parameters alone, and reads $s$ off it.

```python title="toy_attack.py"
# A chosen-ciphertext attack on the toy K-PKE (n = 4, q = 17, du = 4, dv = 3).
# Toy code for learning; real systems use a vetted ML-KEM library.
Q, N = 17, 4
SECRET = [0, 0, 1, -1]                     # the server's s, unknown to the attacker


def decompress(y, d):                      # round(q y / 2^d)
    return (Q * y + (1 << (d - 1))) >> d


def compress1(x):                          # 1 if x is nearer q/2 than 0
    return ((x << 1) + Q // 2) // Q % 2


def oracle(cu, cv):                        # the server decrypts and reveals the bits
    u, v = decompress(cu, 4), decompress(cv, 3)
    return [compress1((v - u * s) % Q) for s in SECRET]   # u' is a constant, so s u' = u s


c, hs = decompress(4, 4), [decompress(y, 3) for y in (3, 4)]
answers = [oracle(4, y) for y in (3, 4)]
table = {tuple(compress1((h - c * s) % Q) for h in hs): s for s in (-1, 0, 1)}
guess = [table[pair] for pair in zip(*answers)]
print("c =", c, " h =", hs, " patterns:", table)
print("answers for h = 6:", answers[0], " for h = 9:", answers[1])
print("recovered s:", guess, " correct:", guess == SECRET)
```

```text output-of="toy_attack"
c = 4  h = [6, 9]  patterns: {(1, 0): -1, (1, 1): 0, (0, 1): 1}
answers for h = 6: [1, 1, 0, 1]  for h = 9: [1, 1, 1, 0]
recovered s: [0, 0, 1, -1]  correct: True
```

The compressed values that produce $u' = 4$, $v' = 6$ and $v' = 9$ are 4, 3 and 4, since $\lceil 17 \cdot 4/16 \rfloor = 4$, $\lceil 17 \cdot 3/8 \rfloor = 6$ and $\lceil 17 \cdot 4/8 \rfloor = 9$. The attacker only ever sends valid-looking ciphertexts.

### The same attack on ML-KEM-512 {#attack-512}

ML-KEM-512 has $k = 2$, $\eta_1 = 3$, $d_u = 10$ and $d_v = 4$, so a secret coefficient is one of seven values from $-3$ to $3$. The attacker puts the compressed value 128 in one position of $u$, which decompresses to

$$
\begin{aligned}
\mathrm{Decompress}_{10}(128) &= \lceil 3329 \cdot 128 / 1024 \rfloor\\
&= \lceil 416.125 \rfloor = 416,
\end{aligned}
$$

about $q/8$. The candidates $c\, s_{i,j}$ are then $-1248, -832, \dots, 1248$ in steps of 416. For $v$ it sends the 4-bit values 3, 5, 7 and 9 in four separate queries, which decompress to $h = 624, 1040, 1456$ and $1873$. With $q = 3329$, $\mathrm{Compress}_1$ returns 1 exactly on $833, \dots, 2496$, and the four answer bits for each secret value are:

| $s_{i,j}$ | $-3$ | $-2$ | $-1$ | $0$ | $1$ | $2$ | $3$ |
|---|---|---|---|---|---|---|---|
| bits for $h = 624, 1040, 1456, 1873$ | 1100 | 1110 | 1111 | 0111 | 0011 | 0001 | 0000 |

The seven patterns are distinct, so four queries recover all 256 coefficients of one secret polynomial, and $4k$ queries recover the whole key. For ML-KEM-512 that is 8 queries. The program runs the attack against the real K-PKE with these parameters (the full module is in the [next section](#algorithms)).

<details><summary>Full program: the attack on K-PKE with the ML-KEM-512 parameters</summary>

```python title="attack512.py"
# The same attack on K-PKE with the ML-KEM-512 parameters: 4 queries per polynomial.
# For learning only; real systems use a vetted ML-KEM library.
from mlkem import PARAMS, Q, N, pke_keygen, pke_decrypt, encode, decode, compress, decompress, ntt_inv

P = PARAMS[512]
k, du, dv = P[0], P[3], P[4]
ek, dkp = pke_keygen(P, bytes(range(32)))            # the server's key pair
log = []


def oracle(c):                                       # decrypts and reveals all 256 bits
    log.append(c)
    return decode(pke_decrypt(P, dkp, c), 1)


c = decompress(128, du)                              # u' = 416, about q/8
hs = [decompress(y, dv) for y in (3, 5, 7, 9)]       # four values of v'
table = {tuple(compress((h - c * s) % Q, 1) for h in hs): s for s in range(-3, 4)}
found = []
for i in range(k):                                   # one secret polynomial at a time
    c1 = b"".join(encode([128 if (p, j) == (i, 0) else 0 for j in range(N)], du) for p in range(k))
    bits = [oracle(c1 + encode([y] * N, dv)) for y in (3, 5, 7, 9)]
    found.append([table[tuple(b[j] for b in bits)] for j in range(N)])
s = [[x - Q if x > Q // 2 else x for x in ntt_inv(decode(dkp[384 * i:384 * i + 384], 12))] for i in range(k)]
print("coefficient of u':", c, " coefficients of v':", hs)
print("patterns:", {v: "".join(map(str, p)) for p, v in sorted(table.items(), key=lambda t: t[1])})
print("queries:", len(log), " secret recovered exactly:", found == s, " first coefficients:", found[0][:6])
```

</details>

```text output-of="attack512"
coefficient of u': 416  coefficients of v': [624, 1040, 1456, 1873]
patterns: {-3: '1100', -2: '1110', -1: '1111', 0: '0111', 1: '0011', 2: '0001', 3: '0000'}
queries: 8  secret recovered exactly: True  first coefficients: [-1, -3, -3, 1, 0, 1]
```

Eight ciphertexts were enough to recover all 512 secret coefficients. A real server rarely hands back the decrypted bits, but it does not need to. If its behaviour depends on whether a guess about the decrypted value is right, the attacker learns the same bits one at a time, with more queries and the same result.

<Quiz id="q2" />

### Reaction and failure attacks {#reaction}

This is the simplest member of a family called **reaction** or **key-mismatch** attacks, in which the attacker learns from how the victim reacts to crafted ciphertexts. A subtler member needs no forgery at all. In a **decryption failure attack** (D'Anvers and colleagues, PKC 2019) the attacker sends honestly generated ciphertexts and only observes whether decryption failed. Each failure says that the noise term was large for this ciphertext, which correlates with the secret, and enough failures pin $s$ down.

Two requirements follow. The scheme must be IND-CCA secure, so that forged ciphertexts teach nothing. And the failure probability $\delta$ must be negligible even for an attacker who makes an enormous number of decapsulation queries. NIST asked the submitters of the competition to assume up to $2^{64}$ of them, which is why the failure rates of ML-KEM sit far below $2^{-64}$.

## The Fujisaki-Okamoto transform {#fo}

The cure goes back to Fujisaki and Okamoto (CRYPTO 1999), and the variant ML-KEM uses follows the modular analysis of Hofheinz, Hövelmanns and Kiltz (TCC 2017). Its idea fits in two steps.

1. **Derandomise.** The sender does not draw fresh randomness for the encryption. It derives the coins $r$ by hashing the message, so the ciphertext becomes a deterministic function of the message and the key.
2. **Re-encrypt.** The receiver decrypts to some $m'$, derives the coins from $m'$ the same way, encrypts again, and accepts only if it gets back exactly the ciphertext it received.

An honest ciphertext passes this check because the receiver repeats exactly what the sender did. A forged one fails, and the receiver learns that it was tampered with before revealing anything that depends on $m'$.

### KeyGen, Encaps and Decaps {#algorithms}

ML-KEM uses three hash functions from the SHA-3 family: $H$ is SHA3-256, $G$ is SHA3-512 with its 64-byte output split into two 32-byte halves, and $J$ is SHAKE256 with a 32-byte output.

**KeyGen.** Draw two random 32-byte seeds $d$ and $z$. Run K-PKE.KeyGen on $d$ to get $\mathrm{ek}_{\mathrm{PKE}}$ and $\mathrm{dk}_{\mathrm{PKE}}$. The encapsulation key is $\mathrm{ek} = \mathrm{ek}_{\mathrm{PKE}}$, and the decapsulation key is

$$
\mathrm{dk} = \mathrm{dk}_{\mathrm{PKE}} \,\|\, \mathrm{ek} \,\|\, H(\mathrm{ek}) \,\|\, z .
$$

**Encaps(ek).** Draw a random 32-byte $m$. Compute $(K, r) = G(m \,\|\, H(\mathrm{ek}))$: the first 32 bytes are the shared key and the last 32 are the coins. Encrypt $c = \text{K-PKE.Encrypt}(\mathrm{ek}, m, r)$ and output $(K, c)$.

**Decaps(dk, c).** Split dk into its four parts, with $h = H(\mathrm{ek})$.

1. $m' = \text{K-PKE.Decrypt}(\mathrm{dk}_{\mathrm{PKE}}, c)$.
2. $(K', r') = G(m' \,\|\, h)$.
3. $\bar K = J(z \,\|\, c)$, computed every time.
4. $c' = \text{K-PKE.Encrypt}(\mathrm{ek}, m', r')$.
5. Return $K'$ if $c' = c$, and $\bar K$ otherwise.

![Two lanes. The upper lane, Encaps, starts from 32 random bytes m, feeds m and H(ek) into G, which outputs the key K and the coins r; K-PKE.Encrypt takes ek, m and r and produces c. An arrow carries c across a dashed line labelled network to the lower lane, Decaps. There K-PKE.Decrypt turns c into m'; G of m' and h gives K' and r'; in parallel J of z and c gives K-bar. K-PKE.Encrypt re-encrypts m' with r' to c'. A diamond asks whether c' equals c; the yes branch outputs K', the no branch outputs K-bar.](figures/fo-flow.svg)

*Figure 2. ML-KEM is K-PKE inside the Fujisaki-Okamoto transform with implicit rejection. Decaps repeats the sender's work and keeps $K'$ only if it reproduces $c$.*

Here is the wrapper in Python, the last part of the module that holds the K-PKE of the previous chapter, generalised to all three parameter sets.

```python id="mlkem-core"
def keygen(P, d, z):                        # ML-KEM.KeyGen_internal
    ek, dkp = pke_keygen(P, d)
    return ek, dkp + ek + H(ek) + z


def ct_equal(a, b):                         # looks at every byte, whatever it finds
    diff = len(a) ^ len(b)
    for x, y in zip(a, b):
        diff |= x ^ y
    return diff == 0


def encaps(P, ek, m):                       # ML-KEM.Encaps_internal
    K, r = G(m + H(ek))                     # key and coins, both from m
    return K, pke_encrypt(P, ek, m, r)


def decaps(P, dk, c):                       # ML-KEM.Decaps_internal
    n = 384 * P[0]
    dkp, ek, h, z = dk[:n], dk[n:2 * n + 32], dk[2 * n + 32:2 * n + 64], dk[2 * n + 64:]
    m2 = pke_decrypt(P, dkp, c)             # m' (wrong if c was forged)
    K2, r2 = G(m2 + h)
    Kbar = J(z + c)                         # computed every time
    c2 = pke_encrypt(P, ek, m2, r2)         # re-encrypt with the derived coins
    return K2 if ct_equal(c, c2) else Kbar
```

<details><summary>Full program: ML-KEM in plain Python</summary>

```python title="mlkem.py"
# ML-KEM (FIPS 203) in plain Python: K-PKE inside, the Fujisaki-Okamoto wrapper outside.
# For learning only: it is slow and not constant time; real systems use a vetted library.
import hashlib

Q, N = 3329, 256
PARAMS = {512: (2, 3, 2, 10, 4), 768: (3, 2, 2, 10, 4), 1024: (4, 2, 2, 11, 5)}  # k, eta1, eta2, du, dv
ZETAS = [pow(17, int(f"{i:07b}"[::-1], 2), Q) for i in range(128)]
GAMMAS = [pow(17, 2 * int(f"{i:07b}"[::-1], 2) + 1, Q) for i in range(128)]


def ntt(f):
    f, i, half = list(f), 1, 128
    while half >= 2:
        for start in range(0, N, 2 * half):
            z, i = ZETAS[i], i + 1
            for j in range(start, start + half):
                t = z * f[j + half] % Q
                f[j + half], f[j] = (f[j] - t) % Q, (f[j] + t) % Q
        half //= 2
    return f


def ntt_inv(f):
    f, i, half = list(f), 127, 2
    while half <= 128:
        for start in range(0, N, 2 * half):
            z, i = ZETAS[i], i - 1
            for j in range(start, start + half):
                t = f[j]
                f[j], f[j + half] = (t + f[j + half]) % Q, z * (f[j + half] - t) % Q
        half *= 2
    return [x * 3303 % Q for x in f]


def mul_ntts(f, g):
    h = []
    for i in range(128):
        a0, a1, b0, b1 = f[2 * i], f[2 * i + 1], g[2 * i], g[2 * i + 1]
        h += [(a0 * b0 + a1 * b1 * GAMMAS[i]) % Q, (a0 * b1 + a1 * b0) % Q]
    return h


def add(*ps):
    return [sum(c) % Q for c in zip(*ps)]


def dot(row, vec):
    return add(*[mul_ntts(a, b) for a, b in zip(row, vec)])


def H(b):                                   # SHA3-256
    return hashlib.sha3_256(b).digest()


def G(b):                                   # SHA3-512, split into two 32-byte halves
    h = hashlib.sha3_512(b).digest()
    return h[:32], h[32:]


def J(b):                                   # SHAKE256 with a 32-byte output
    return hashlib.shake_256(b).digest(32)


def prf(eta, s, n):
    return hashlib.shake_256(s + bytes([n])).digest(64 * eta)


def cbd(B, eta):
    b = [(x >> j) & 1 for x in B for j in range(8)]
    return [(sum(b[2 * i * eta:(2 * i + 1) * eta]) - sum(b[(2 * i + 1) * eta:(2 * i + 2) * eta])) % Q
            for i in range(N)]


def sample_ntt(rho, j, i):
    n = 504
    while True:
        B, a = hashlib.shake_128(rho + bytes([j, i])).digest(n), []
        for p in range(0, n - 2, 3):
            for d in (B[p] + 256 * (B[p + 1] % 16), B[p + 1] // 16 + 16 * B[p + 2]):
                if d < Q and len(a) < N:
                    a.append(d)
            if len(a) == N:
                return a
        n += 168


def encode(F, d):                           # ByteEncode_d: 256 d-bit numbers in 32d bytes
    return sum(a << (d * i) for i, a in enumerate(F)).to_bytes(32 * d, "little")


def decode(B, d):
    v = int.from_bytes(B, "little")
    return [(v >> (d * i)) & ((1 << d) - 1) for i in range(N)]


def compress(x, d):                         # round(2^d x / q) mod 2^d
    return ((x << d) + Q // 2) // Q % (1 << d)


def decompress(y, d):                       # round(q y / 2^d)
    return (Q * y + (1 << (d - 1))) >> d


def pke_keygen(P, d):
    k, eta1 = P[0], P[1]
    rho, sigma = G(d + bytes([k]))
    A = [[sample_ntt(rho, j, i) for j in range(k)] for i in range(k)]
    s = [ntt(cbd(prf(eta1, sigma, n), eta1)) for n in range(k)]
    e = [ntt(cbd(prf(eta1, sigma, n), eta1)) for n in range(k, 2 * k)]
    t = [add(dot(A[i], s), e[i]) for i in range(k)]
    return b"".join(encode(p, 12) for p in t) + rho, b"".join(encode(p, 12) for p in s)


def pke_encrypt(P, ek, m, r):
    k, eta1, eta2, du, dv = P
    t = [decode(ek[384 * i:384 * (i + 1)], 12) for i in range(k)]
    rho = ek[384 * k:]
    A = [[sample_ntt(rho, j, i) for j in range(k)] for i in range(k)]
    y = [ntt(cbd(prf(eta1, r, n), eta1)) for n in range(k)]
    e1 = [cbd(prf(eta2, r, n), eta2) for n in range(k, 2 * k)]
    e2 = cbd(prf(eta2, r, 2 * k), eta2)
    u = [add(ntt_inv(dot([A[j][i] for j in range(k)], y)), e1[i]) for i in range(k)]
    mu = [decompress(bit, 1) for bit in decode(m, 1)]
    v = add(ntt_inv(dot(t, y)), e2, mu)
    c1 = b"".join(encode([compress(x, du) for x in p], du) for p in u)
    return c1 + encode([compress(x, dv) for x in v], dv)


def pke_decrypt(P, dkp, c):
    k, du, dv = P[0], P[3], P[4]
    u = [[decompress(x, du) for x in decode(c[32 * du * i:32 * du * (i + 1)], du)] for i in range(k)]
    v = [decompress(x, dv) for x in decode(c[32 * du * k:], dv)]
    s = [decode(dkp[384 * i:384 * (i + 1)], 12) for i in range(k)]
    w = [(a - b) % Q for a, b in zip(v, ntt_inv(dot(s, [ntt(p) for p in u])))]
    return encode([compress(x, 1) for x in w], 1)


def keygen(P, d, z):                        # ML-KEM.KeyGen_internal
    ek, dkp = pke_keygen(P, d)
    return ek, dkp + ek + H(ek) + z


def ct_equal(a, b):                         # looks at every byte, whatever it finds
    diff = len(a) ^ len(b)
    for x, y in zip(a, b):
        diff |= x ^ y
    return diff == 0


def encaps(P, ek, m):                       # ML-KEM.Encaps_internal
    K, r = G(m + H(ek))                     # key and coins, both from m
    return K, pke_encrypt(P, ek, m, r)


def decaps(P, dk, c):                       # ML-KEM.Decaps_internal
    n = 384 * P[0]
    dkp, ek, h, z = dk[:n], dk[n:2 * n + 32], dk[2 * n + 32:2 * n + 64], dk[2 * n + 64:]
    m2 = pke_decrypt(P, dkp, c)             # m' (wrong if c was forged)
    K2, r2 = G(m2 + h)
    Kbar = J(z + c)                         # computed every time
    c2 = pke_encrypt(P, ek, m2, r2)         # re-encrypt with the derived coins
    return K2 if ct_equal(c, c2) else Kbar
```

</details>

The functions take $d$, $z$ and $m$ as arguments instead of drawing them, which is how FIPS 203 writes its internal algorithms. That makes them testable. NIST publishes known-answer tests: fixed inputs together with the exact bytes a correct implementation must output. The program below reads one key-generation test, one encapsulation test and one decapsulation test with a deliberately altered ciphertext, all for ML-KEM-768, and compares every byte.

<details><summary>Full program: the known-answer tests</summary>

```python title="kat.py"
# ML-KEM-768 against NIST's published known-answer tests for FIPS 203.
# For learning only; real systems use a vetted ML-KEM library.
from mlkem import PARAMS, keygen, encaps, decaps, J

P = PARAMS[768]
T = {}
for line in open("kat768.txt"):
    if " = " in line:
        name, value = line.split(" = ")
        T[name] = bytes.fromhex(value.strip())

ek, dk = keygen(P, T["keygen.d"], T["keygen.z"])
print("sizes in bytes: ek", len(ek), "dk", len(dk))
print("KeyGen(d, z) gives the published ek and dk:", (ek, dk) == (T["keygen.ek"], T["keygen.dk"]))
K, c = encaps(P, T["encaps.ek"], T["encaps.m"])
print("Encaps(ek, m) gives the published c and K:", (c, K) == (T["encaps.c"], T["encaps.k"]))
print("sizes in bytes: c", len(c), "K", len(K))
dk2, bad = T["reject.dk"], T["reject.c"]    # a ciphertext the test has altered
print("Decaps(dk, altered c) gives the published key:", decaps(P, dk2, bad) == T["reject.k"])
print("... and that key is J(z || c):", J(dk2[-32:] + bad) == T["reject.k"])
mine = keygen(P, bytes(32), bytes([1]) * 32)    # a key pair of our own
K1, c1 = encaps(P, mine[0], bytes([7]) * 32)
print("our own round trip agrees:", decaps(P, mine[1], c1) == K1)
```

</details>

```text output-of="kat"
sizes in bytes: ek 1184 dk 2400
KeyGen(d, z) gives the published ek and dk: True
Encaps(ek, m) gives the published c and K: True
sizes in bytes: c 1088 K 32
Decaps(dk, altered c) gives the published key: True
... and that key is J(z || c): True
our own round trip agrees: True
```

### Why re-encryption stops forgeries {#reencrypt}

Take any forged ciphertext $c^*$. Decryption turns it into some message $m^*$, and the check passes only if $c^*$ is exactly the honest encryption of $m^*$ under the coins $G(m^* \,\|\, h)$. There are two cases.

- The attacker knows $m^*$. Then it can compute $(K^*, r^*) = G(m^* \,\|\, H(\mathrm{ek}))$ itself, so the oracle's answer tells it nothing it did not already have.
- The attacker does not know $m^*$. Then producing a ciphertext that matches the re-encryption means predicting the coins that $G$ will output for an input it cannot write down. If $G$ behaves like a random function, each attempt succeeds with probability $2^{-256}$.

Either way the check rejects the forgery, and Decaps returns $J(z \,\|\, c^*)$, a value that depends on $z$ and $c^*$ and on nothing about $s$. The program sends the eight forged ciphertexts of the attack on ML-KEM-512 to Decaps.

<details><summary>Full program: forged ciphertexts against ML-KEM Decaps</summary>

```python title="fo_attack.py"
# The 8 forged ciphertexts again, now sent to ML-KEM-512 Decaps instead of K-PKE.
# For learning only; real systems use a vetted ML-KEM library.
from mlkem import PARAMS, N, keygen, encaps, decaps, encode, J

P = PARAMS[512]
k, du, dv = P[0], P[3], P[4]
ek, dk = keygen(P, bytes(range(32)), bytes([5]) * 32)
z = dk[-32:]
print("ML-KEM-512 sizes in bytes: ek", len(ek), "dk", len(dk))
replies = []
for i in range(k):
    c1 = b"".join(encode([128 if (p, j) == (i, 0) else 0 for j in range(N)], du) for p in range(k))
    for y in (3, 5, 7, 9):
        forged = c1 + encode([y] * N, dv)
        replies.append((decaps(P, dk, forged), J(z + forged)))
print("forged ciphertexts:", len(replies), " all answered with J(z || c):", all(a == b for a, b in replies))
print("distinct replies:", len({a for a, _ in replies}))
K, c = encaps(P, ek, bytes([42]) * 32)                # an honest sender
print("honest ciphertext", len(c), "bytes:", "accepted" if decaps(P, dk, c) == K else "rejected")
```

</details>

```text output-of="fo_attack"
ML-KEM-512 sizes in bytes: ek 800 dk 1632
forged ciphertexts: 8  all answered with J(z || c): True
distinct replies: 8
honest ciphertext 768 bytes: accepted
```

The eight replies are eight unrelated 32-byte strings. The patterns that betrayed $s$ in K-PKE never reach the attacker.

<Quiz id="q3" />

### Implicit rejection {#implicit}

When the check fails, ML-KEM does not report an error. It returns the pseudorandom key $\bar K = J(z \,\|\, c)$, a choice called **implicit rejection**. The attacker sees a 32-byte key either way and cannot tell from the output whether its ciphertext was accepted. The protocol still fails, a moment later, when the two sides find that their keys disagree and the first encrypted message does not authenticate.

Explicit rejection, returning an error symbol, can also be proved secure. Implicit rejection gives a tighter proof, and it removes an error branch that implementations have often got wrong: a distinct error code, a different log line or an early return is exactly the kind of reaction the attacks of the previous section feed on. The secret seed $z$ makes $\bar K$ unpredictable to anyone without dk, and because $\bar K$ depends on $c$, every forged ciphertext gets its own unrelated answer.

### Comparing in constant time {#ct-compare}

The comparison $c' = c$ is itself a decryption oracle if it is written carelessly. The re-encryption $c'$ depends on $m'$ and therefore on the secret. An early-exit comparison returns as soon as it meets two bytes that differ, so the time it takes tells the attacker how many leading bytes of the forgery matched $c'$. That is enough to rebuild a reaction attack through a timer. FIPS 203 requires the comparison and the selection between $K'$ and $\bar K$ to run in time independent of the data.

The program counts the bytes each comparison examines for forgeries that agree with $c'$ on 0, 1, 500 and 1087 leading bytes. Python is not constant time even with the careful loop, so the program also calls `hmac.compare_digest`, the standard library's constant-time comparison.

<details><summary>Full program: early-exit and constant-time comparison</summary>

```python title="compare.py"
# Comparing c with the re-encryption c': an early-exit loop does work that
# grows with the number of matching leading bytes; a constant-time loop does not.
import hmac


def early_exit_equal(a, b):                # stops at the first difference
    steps = 0
    for x, y in zip(a, b):
        steps += 1
        if x != y:
            return False, steps
    return len(a) == len(b), steps


def constant_time_equal(a, b):             # visits every byte, whatever it finds
    diff, steps = len(a) ^ len(b), 0
    for x, y in zip(a, b):
        diff |= x ^ y
        steps += 1
    return diff == 0, steps


c_prime = bytes(i * 7 % 256 for i in range(1088))   # stands for c', 1088 bytes
for prefix in (0, 1, 500, 1087):                    # forgeries that match c' this far
    forged = c_prime[:prefix] + bytes([c_prime[prefix] ^ 1]) + c_prime[prefix + 1:]
    print(f"{prefix:4} matching bytes: early exit {early_exit_equal(c_prime, forged)[1]:4} steps,"
          f" constant time {constant_time_equal(c_prime, forged)[1]} steps,"
          f" compare_digest says equal: {hmac.compare_digest(c_prime, forged)}")
```

</details>

```text output-of="compare"
   0 matching bytes: early exit    1 steps, constant time 1088 steps, compare_digest says equal: False
   1 matching bytes: early exit    2 steps, constant time 1088 steps, compare_digest says equal: False
 500 matching bytes: early exit  501 steps, constant time 1088 steps, compare_digest says equal: False
1087 matching bytes: early exit 1088 steps, constant time 1088 steps, compare_digest says equal: False
```

The last line of `decaps` above still chooses with a Python `if`. A C implementation turns the result of the comparison into a mask of all ones or all zeros and combines $K'$ and $\bar K$ with AND and OR, so the same instructions run in both cases.

### Why the hash of ek goes into G {#hash-ek}

The input to $G$ is $m \,\|\, H(\mathrm{ek})$, which ties the key and the coins to the public key as well as the message. Sending the same $m$ to two different keys therefore gives unrelated coins and unrelated keys.

Without $H(\mathrm{ek})$, an attacker facing many users could precompute work once and reuse it against all of them, which makes multi-target attacks cheaper. A key-substitution attacker who swaps in a related public key would also gain, because the shared secret would not record which key was used. With the hash included, the shared secret depends on the exact encapsulation key, a binding property that some protocols rely on. Storing $H(\mathrm{ek})$ inside dk saves the receiver from hashing ek again on every Decaps.

<Quiz id="q4" />

### The shape of the security theorem {#theorem}

Bos and colleagues (EuroS&P 2018), building on Hofheinz, Hövelmanns and Kiltz, prove a bound of the following form for a quantum adversary $\mathcal{A}$ that calls the hash functions, modelled as random oracles, $q_H$ times and asks Decaps $q_D$ times.

> [!THEOREM] IND-CCA security of ML-KEM (shape)
> $$
> \begin{aligned}
> &\mathrm{Adv}^{\mathrm{IND\text{-}CCA}}(\mathcal{A})\\
> &\quad \le 2\,\mathrm{Adv}^{\mathrm{MLWE}}_{k,k,\eta_1}(\mathcal{B}_1)\\
> &\qquad + 2\,\mathrm{Adv}^{\mathrm{MLWE}}_{k,k+1,\eta_2}(\mathcal{B}_2)\\
> &\qquad + C \cdot \mathrm{fail}(q_H, \delta)\\
> &\qquad + \mathrm{poly}(q_H, q_D)/2^{256} .
> \end{aligned}
> $$

Each term pays for one step of the proof. The first Module-LWE term pays for replacing $t$ in the public key by a uniform vector, and the second for replacing the ciphertext $(u, v)$ by uniform values, at which point the message is hidden perfectly. The last term pays for an adversary who guesses hash outputs, each with probability $2^{-256}$. The failure term pays for ciphertexts that do not decrypt correctly: an adversary who could find them could use them as in the failure attacks of the [first section](#reaction).

> [!DEEPER] Going deeper
> In the quantum random-oracle model (QROM) an adversary is allowed to send $G$ a superposition of inputs, and the failure term is what this costs the proof. Some proofs give $q_H^2\, \delta$, others $q_H \sqrt{\delta}$. Read literally, with $q_H = 2^{64}$ and the ML-KEM-512 value $\delta = 2^{-138.8}$, the first form gives $2^{128 - 138.8} = 2^{-10.8}$ and the second $2^{64 - 69.4} = 2^{-5.4}$, neither of them negligible. Nobody knows an attack that comes close to these numbers, and most researchers attribute the gap to a loose proof technique. It is one reason why tightness, how closely a proof's bound tracks the best known attack, gets close attention in post-quantum cryptography.

## Parameter sets, sizes and security {#parameters}

FIPS 203 defines three parameter sets. All of them use $n = 256$ and $q = 3329$ and give a 32-byte shared secret. They differ in the module rank $k$, the noise widths and the compression. Sizes are in bytes, and $\delta$ is the probability that an honest ciphertext fails to decrypt.

| Parameter set | $k$ | $\eta_1$, $\eta_2$ | $(d_u, d_v)$ | NIST category |
|---|---|---|---|---|
| ML-KEM-512 | 2 | 3, 2 | (10, 4) | 1 |
| ML-KEM-768 | 3 | 2, 2 | (10, 4) | 3 |
| ML-KEM-1024 | 4 | 2, 2 | (11, 5) | 5 |

| Parameter set | ek | dk | ciphertext | $\delta$ | core-SVP, classical and quantum |
|---|---|---|---|---|---|
| ML-KEM-512 | 800 | 1632 | 768 | $2^{-138.8}$ | $2^{118}$, $2^{107}$ |
| ML-KEM-768 | 1184 | 2400 | 1088 | $2^{-164.8}$ | $2^{183}$, $2^{166}$ |
| ML-KEM-1024 | 1568 | 3168 | 1568 | $2^{-174.8}$ | $2^{256}$, $2^{232}$ |

The core-SVP figures are the designers' estimates of the cost of the best known lattice attack, the primal attack, counted conservatively. They are lower bounds under a deliberately pessimistic cost model, and they are estimates that may move as attacks improve.

### Where the byte counts come from {#sizes}

Every size follows from one packing rule: 256 coefficients of $d$ bits each fill $256d/8 = 32d$ bytes.

- **Encapsulation key.** $k$ polynomials with 12-bit coefficients plus the 32-byte seed $\rho$:
  $$|\mathrm{ek}| = 384k + 32,$$
  which gives $384 \cdot 2 + 32 = 800$, $384 \cdot 3 + 32 = 1184$ and $384 \cdot 4 + 32 = 1568$.
- **Ciphertext.** $k$ polynomials of $d_u$ bits and one of $d_v$ bits:
  $$|c| = 32\,(d_u k + d_v),$$
  which gives $32\,(20 + 4) = 768$, $32\,(30 + 4) = 1088$ and $32\,(44 + 5) = 1568$.
- **Decapsulation key.** $\hat s$ (384k bytes), a copy of ek (384k + 32), $H(\mathrm{ek})$ (32) and $z$ (32):
  $$|\mathrm{dk}| = 768k + 96,$$
  which gives $1632$, $2400$ and $3168$.

The programs above measured the same lengths: 800, 1632 and 768 bytes for ML-KEM-512 and 1184, 2400 and 1088 for ML-KEM-768.

Compression matters most for the ciphertext. Sent with full 12-bit coefficients, an ML-KEM-768 ciphertext would take $384 \cdot (3 + 1) = 1536$ bytes. Compressed it takes 1088, a saving of 448 bytes or about 29%. The price is extra rounding noise, which the failure probabilities in the table already include. For ML-KEM-512 the designers count that rounding noise as part of what makes the ciphertext hard to attack. Without it, the estimate for recovering the message from a ciphertext falls from $2^{118}$ to $2^{112}$.

![Horizontal bar chart of the bytes each side sends in one key exchange. For each scheme two bars: the public key or key share, and the ciphertext or reply. X25519: 32 and 32. RSA-2048: 256 and 256. ML-KEM-512: 800 and 768. ML-KEM-768: 1184 and 1088. ML-KEM-1024: 1568 and 1568. The X25519 bars are barely visible next to the lattice bars.](figures/sizes.svg)

*Figure 3. Bytes each side sends in one key exchange. RSA-2048 is shown with the size of its modulus for scale.*

Against X25519, whose public values are 32 bytes each, ML-KEM keys and ciphertexts are 24 to 49 times larger, yet they still fit in the first flight of a TLS handshake. In speed ML-KEM does well: on a laptop core, key generation, encapsulation and decapsulation of ML-KEM-768 each take some tens of microseconds, which is faster than an X25519 exchange. The number-theoretic transform of the previous chapter is the reason.

### Why three sizes, and why 768 {#three-sizes}

Category 1 means at least as hard to break as AES-128 by key search. NIST's own analysis of dual lattice attacks in 2022 and 2023 led to a public debate about whether ML-KEM-512 clears category 1 under every way of counting the cost of an attack. ML-KEM-768 sits in category 3 with a comfortable margin, and its key and ciphertext together take $1184 + 1088 = 2272$ bytes against $800 + 768 = 1568$ for ML-KEM-512, about 45% more. FIPS 203 recommends ML-KEM-768 as the default, and the TLS hybrid uses it. ML-KEM-1024 is for secrets that must stay safe for a very long time where bandwidth is not a concern. Because the core-SVP figures may move as lattice attacks improve, a migration plan should be able to change parameter sets without a redesign.

<Quiz id="q5" />

## Where the mathematics meets the silicon {#silicon}

The security theorem is about the algorithm. An attacker who measures how long Decaps takes, or how much power it draws, attacks the implementation, and the theorem says nothing about that. ML-KEM implementations must be **constant time**: no branch, memory address or variable-latency instruction may depend on secret data.

Most of ML-KEM touches secrets, but the dangerous places are few.

- **The binomial sampler.** It counts bits of secret coins and must do so without branching on them.
- **The comparison and the key selection** in Decaps, as the [previous section](#ct-compare) showed.
- **The NTT and every modular reduction.** These must be branch-free.
- **Rejection sampling of the matrix.** SampleNTT may branch and run for a variable time, because $\hat A$ is grown from the public seed $\rho$.

The trap in the modular reductions is the remainder operator. In C, `x % q` or `x / q` with a variable `x` compiles on many platforms to a hardware division whose latency depends on its operands. Late in 2023, a team led by Daniel Bernstein found that the compression step of the reference implementation, written as `((x << d) + q/2) / q`, compiled to such a variable-time division with several compilers on several CPUs. Decapsulation compresses values derived from the secret, and the timing of a decapsulation oracle was enough to recover the secret key. The vulnerability was named **KyberSlash**. The fix replaces the division by a multiplication with a precomputed constant followed by a shift, which takes the same time for every input. The program checks that the replacement, with $M = \lceil 2^{32}/q \rceil$, gives the same answer on every input for every $d$ that ML-KEM uses.

<details><summary>Full program and output: division-free compression</summary>

```python title="compress_mul.py"
# Compress_d without a division: the KyberSlash fix, checked on every input.
# Toy code for learning; real systems use a vetted ML-KEM library.
Q, SHIFT = 3329, 32
M = -(-(1 << SHIFT) // Q)                   # ceil(2^32 / q)


def compress_div(x, d):                     # the form that became a variable-time divide
    return ((x << d) + Q // 2) // Q % (1 << d)


def compress_mul(x, d):                     # multiply by a constant, shift, mask
    return (((x << d) + Q // 2) * M >> SHIFT) & ((1 << d) - 1)


for d in (1, 4, 5, 10, 11):
    same = all(compress_div(x, d) == compress_mul(x, d) for x in range(Q))
    print(f"d = {d:2}: multiply-and-shift equals division for all {Q} inputs: {same}")
biggest = (((Q - 1) << 11) + Q // 2) * M
print("M =", M, "; the largest product needs", biggest.bit_length(), "bits")
```

```text output-of="compress_mul"
d =  1: multiply-and-shift equals division for all 3329 inputs: True
d =  4: multiply-and-shift equals division for all 3329 inputs: True
d =  5: multiply-and-shift equals division for all 3329 inputs: True
d = 10: multiply-and-shift equals division for all 3329 inputs: True
d = 11: multiply-and-shift equals division for all 3329 inputs: True
M = 1290168 ; the largest product needs 43 bits
```

</details>

A product of 43 bits fits a 64-bit multiplication, which runs in constant time on mainstream processors. The lesson reaches beyond this one bug: a scheme with a security proof can still ship reference code that leaks, because the proof covers the algorithm and the compiler decides the instructions.

**Test vectors before cycle counts.** FIPS 203 specifies every step down to the byte: the binomial sampler, SampleNTT and every encoding. Its internal key generation and encapsulation take the random seeds as arguments, and these derandomised forms exist only for testing. A conforming implementation must produce byte-identical outputs from the same seeds, which is what the known-answer test in the [algorithms section](#algorithms) checked. An optimised implementation should pass such tests before anyone measures how fast it is.

Timing is not the only side channel. On embedded devices, power and electromagnetic measurements can expose the sampler or the NTT, and a fault injected during the re-encryption check can make Decaps accept a forged ciphertext. Converting $\hat s$ back to $s$ in memory creates one more target, and a decapsulation key used carelessly, for example in more than one protocol, widens the attack surface. These threats apply to every public-key scheme. They matter more for ML-KEM because the scheme and its implementations are young. The [hardware-security chapter on cryptography](/crypto-essentials-for-hardware-security) covers these channels in depth.

**Problem.** A fault attacker can make one instruction of Decaps misbehave, and chooses the branch that selects between $K'$ and $\bar K$ so that Decaps always returns $K'$. What can it do with the forged ciphertexts of the attack section?

> [!SOLUTION] Show solution
> 1. With the check skipped, Decaps always returns $K'$, the first half of $G(m' \,\|\, h)$. The attacker knows $h = H(\mathrm{ek})$, so it can compute the key that any guessed $m'$ would give.
> 2. It forges a ciphertext whose decryption it knows in every bit but one. It sends the compressed value 1 in position 0 of $u$, which decompresses to the small constant 3, so $3\, s_{i,j}$ lies between $-9$ and 9. It sets $v'_j = 832$ for one target coefficient $j$ and $v' = 1665$ everywhere else. Every other coefficient of $w$ is then within 9 of $1665$, safely inside the region where the bit is 1.
> 3. Bit $j$ is 1 exactly when $832 - 3\, s_{i,j} \ge 833$, that is when $s_{i,j} \le -1$. The attacker hashes the two candidate messages, all ones and all ones with bit $j$ cleared, and sees which one matches the returned key. That is one bit about $s_{i,j}$ per query, and other constants give other thresholds, so a few queries per coefficient recover $s$.
>
> The fault turns ML-KEM back into K-PKE with a slower oracle. Implementations that must resist faults therefore perform the check redundantly, for example twice in different ways.

<Quiz id="q6" />

## Hybrid key exchange in TLS 1.3 {#hybrid}

Most deployed ML-KEM runs inside a hybrid with a classical exchange. Since 2022 every Cloudflare customer has been able to use an earlier Kyber-based hybrid. In 2024 Chrome enabled a Kyber hybrid for desktop users without any setting to change, and Firefox added X25519MLKEM768 in the same year. Apple switched it on in its operating systems with the version 26 releases of 2025. In August 2026 the IETF published the hybrid for TLS 1.3 as RFC 10024.

**X25519MLKEM768** is a TLS 1.3 key-exchange group that runs an ML-KEM-768 encapsulation and an X25519 Diffie-Hellman exchange side by side in the same two messages. Write $G$ for the X25519 base point, which has prime order $\ell$.

1. The client generates an ML-KEM-768 key pair $(\mathrm{ek}, \mathrm{dk})$ and an X25519 secret $x$ with $X = xG$. Its ClientHello carries the key share $\mathrm{ek} \,\|\, X$, which is $1184 + 32 = 1216$ bytes.
2. The server runs $\mathrm{Encaps}(\mathrm{ek})$ to get $(ss_{\mathrm{ML}}, c)$, picks its own $y$ with $Y = yG$, and computes $ss_X = yX$. Its ServerHello carries $c \,\|\, Y$, which is $1088 + 32 = 1120$ bytes.
3. The client computes $ss_{\mathrm{ML}} = \mathrm{Decaps}(\mathrm{dk}, c)$ and $ss_X = xY$.
4. Both sides form $ss = ss_{\mathrm{ML}} \,\|\, ss_X$, which is $32 + 32 = 64$ bytes, and feed it into the HKDF-based key schedule of TLS 1.3, which derives the handshake and traffic keys.

![A sequence diagram with a Client lane on the left and a Server lane on the right. The client makes ek, dk and x, X = xG. An arrow labelled ClientHello key_share: ek || X, 1216 bytes, goes to the server. The server runs Encaps(ek) to get ss_ML and c, picks y, Y = yG and computes ss_X = yX. An arrow labelled ServerHello key_share: c || Y, 1120 bytes, returns to the client. The client computes ss_ML = Decaps(dk, c) and ss_X = xY. At the bottom both lanes hold ss = ss_ML || ss_X, 64 bytes, which goes into HKDF to give the handshake keys.](figures/hybrid-tls.svg)

*Figure 4. The X25519MLKEM768 exchange. The ML-KEM part comes first in each key share and in the combined secret.*

The program runs the whole exchange with the module of this chapter and an X25519 written from RFC 7748, which it checks against the RFC's test vectors. It then changes one bit of the ML-KEM secret and compares two ways of combining the secrets, discussed below.

<details><summary>Full program: the hybrid exchange</summary>

```python title="hybrid.py"
# A toy X25519MLKEM768 exchange: two key shares, one 64-byte secret, then HKDF-Extract.
# For learning only; real systems use a vetted TLS library.
import hashlib, hmac
from mlkem import PARAMS, keygen, encaps, decaps
from x25519 import x25519, BASE, rfc7748_ok

P = PARAMS[768]
rand = lambda label: hashlib.sha3_256(label).digest()     # fixed stand-ins for random bytes
ek, dk = keygen(P, rand(b"d"), rand(b"z"))                 # client
x = rand(b"x")
client_share = ek + x25519(x, BASE)                        # ClientHello key_share
ss_ml, c = encaps(P, client_share[:1184], rand(b"m"))      # server
y = rand(b"y")
server_share = c + x25519(y, BASE)                         # ServerHello key_share
server_ss = ss_ml + x25519(y, client_share[1184:])         # ML-KEM secret first
client_ss = decaps(P, dk, server_share[:1088]) + x25519(x, server_share[1088:])
print("X25519 passes the RFC 7748 vectors:", rfc7748_ok())
print("client share", len(client_share), "bytes, server share", len(server_share), "bytes")
print("same", len(client_ss), "byte secret on both sides:", client_ss == server_ss)
extract = lambda ikm: hmac.new(bytes(32), ikm, hashlib.sha256).digest()
flip = bytes([client_ss[0] ^ 1]) + client_ss[1:]           # one bit of ss_ML changed
xor = lambda a, b: bytes(p ^ q for p, q in zip(a, b))
print("XOR combiner, outputs differ by:", xor(xor(client_ss[:32], client_ss[32:]),
                                              xor(flip[:32], flip[32:]))[:4].hex())
print("HKDF of the concatenation, bits that differ:",
      bin(int.from_bytes(xor(extract(client_ss), extract(flip)), "big")).count("1"), "of 256")
```

</details>

```text output-of="hybrid"
X25519 passes the RFC 7748 vectors: True
client share 1216 bytes, server share 1120 bytes
same 64 byte secret on both sides: True
XOR combiner, outputs differ by: 01000000
HKDF of the concatenation, bits that differ: 128 of 256
```

<details><summary>Full program: X25519 from RFC 7748</summary>

```python title="x25519.py"
# X25519 (RFC 7748) in plain Python, checked against the RFC's test vectors.
# For learning only: not constant time; real systems use a vetted library.
P = 2 ** 255 - 19
BASE = (9).to_bytes(32, "little")


def x25519(k, u):
    k = bytearray(k)
    k[0] &= 248
    k[31] = (k[31] & 127) | 64              # clamp the scalar
    k = int.from_bytes(k, "little")
    x1 = int.from_bytes(u, "little") & ((1 << 255) - 1)
    x2, z2, x3, z3, swap = 1, 0, x1, 1, 0
    for t in reversed(range(255)):          # the Montgomery ladder
        bit = (k >> t) & 1
        if swap ^ bit:
            x2, x3, z2, z3 = x3, x2, z3, z2
        swap = bit
        a, b, c, d = x2 + z2, x2 - z2, x3 + z3, x3 - z3
        aa, bb, da, cb = a * a, b * b, d * a, c * b
        e = aa - bb
        x3, z3 = (da + cb) ** 2 % P, x1 * (da - cb) ** 2 % P
        x2, z2 = aa * bb % P, e * (aa + 121665 * e) % P
    if swap:
        x2, z2 = x3, z3
    return (x2 * pow(z2, P - 2, P) % P).to_bytes(32, "little")


def rfc7748_ok():                           # Section 5.2 and Section 6.1 of RFC 7748
    h = bytes.fromhex
    one = x25519(h("a546e36bf0527c9d3b16154b82465edd62144c0ac1fc5a18506a2244ba449ac4"),
                 h("e6db6867583030db3594c1a424b15f7c726624ec26b3353b10a903a6d0ab1c4c"))
    alice = h("77076d0a7318a57d3c16c17251b26645df4c2f87ebc0992ab177fba51db92c2a")
    bob = h("5dab087e624a8a4b79e17f8b83800ee66f3bb1292618b6fd1c2f8b27ff88e0eb")
    return (one == h("c3da55379de9c6908e94ea4df28d084f32eccf03491c71f754b4075577a28552")
            and x25519(alice, BASE) == h("8520f0098930a754748b7ddcb43ef75a0dbf3a0d26381af4eba4a98eaa9b4e6a")
            and x25519(bob, BASE) == h("de9edb7d7b7dc1b4d35b61c2ece435373f8343c85b78674dadfc7e146f882b4f")
            and x25519(alice, x25519(bob, BASE))
            == h("4a5d9d5ba4ce2de1728e3bf480350f25e07e21c947d19e3376f09b3c1e161742"))
```

</details>

**Why hybrid.** The case for ML-KEM rests on the belief, well supported but unproven, that Module-LWE is hard, and the scheme is young compared with elliptic curves. A hybrid hedges both ways. If someone finds a classical attack on Module-LWE, X25519 still protects today's traffic. If a large quantum computer arrives, Shor's algorithm breaks X25519 and ML-KEM still protects it. An attacker must break both, with a lattice attack for one and Shor's algorithm for the other.

**What it costs.** The client's key share grows from 32 to 1216 bytes, an extra 1184 bytes in the first flight, plus the processing time of ML-KEM. When Chrome tested the change on desktop in 2024, the ClientHello became too large for a single network packet, which made the median TLS handshake about 4% slower. The difference was judged unnoticeable on desktop, but it was noticeable on Android, where the change was held back at first.

**Combining the secrets.** TLS concatenates the two secrets, ML-KEM first, and feeds the 64 bytes to the key schedule, which hashes them with HKDF. A plainer idea is to XOR the two 32-byte secrets, and it is weaker. Suppose the KEM is broken in a way that lets an attacker alter a ciphertext so that its secret changes from $a$ to $a \oplus \Delta$ for a known $\Delta$. Then the XOR output changes by exactly $\Delta$, a predictable relation between two sessions, which the program shows with $\Delta = 1$ in the first byte. Through a hash of the concatenation the same change flips about half of the output bits, and no relation survives.

<Quiz id="q7" />

<Quiz id="q8" />

The next chapter turns from encryption to signatures, where lattices meet a harder problem: a signature must prove knowledge of the secret without leaking it, and the first lattice signatures leaked it through their outputs. It starts with [Schnorr signatures and their lattice version](/lattice-signatures-from-schnorr).
