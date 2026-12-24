---
title: "Pseudorandom Generators and Functions: PRGs, PRFs, PRPs and the Switching Lemma"
slug: "pseudorandomness"
date: "2026-12-24"
updated: "2026-12-24"
description: "How a short random key is stretched into things that look random to every efficient observer: pseudorandom generators, functions and permutations, the GGM tree and the Luby-Rackoff theorem that build each from another, and the switching lemma that says how much data a block cipher may process under one key."
tags: [cryptography, pseudorandom-generator, pseudorandom-function, pseudorandom-permutation, ggm, luby-rackoff, switching-lemma, block-cipher]
series: "cryptography"
series_order: 13
teaches: [crypto-prg-definition, crypto-prg-expansion, crypto-one-way-function, crypto-hard-core-predicate, crypto-goldreich-levin, crypto-prg-from-owf, crypto-next-bit-test, crypto-prf-definition, crypto-random-function-size, crypto-prf-applications, crypto-prf-domain-extension, crypto-ggm, crypto-prp-definition, crypto-strong-prp, crypto-luby-rackoff, crypto-switching-lemma, crypto-block-size-limit, crypto-pseudorandom-existence]
mentions: [crypto-hybrid-argument, crypto-birthday-bound, crypto-difference-lemma, crypto-reduction, aes, hmac, hkdf, cbc-mac, cmac, ctr-mode, gcm, chacha20, triple-des, blowfish, sweet32, feistel-network]
prerequisites: [reduction-proofs]
merged_from: []
---

A one-time pad needs as much key as message, and a MAC built from a truly random function would need a table with one entry for every possible message. Real systems hold a 128-bit or 256-bit key and nothing more. Everything they do with it rests on three objects that turn a short random key into something that looks random to every efficient observer: pseudorandom generators, pseudorandom functions and pseudorandom permutations.

This chapter defines each of them as a [security game](/security-games#game), shows how each one is built from another, and works out how long a block cipher may be treated as a random function. The proofs are [reductions](/reduction-proofs) and [hybrid arguments](/probability-for-cryptographers#hybrids), and the numbers come from the [birthday bound](/probability-for-cryptographers#birthday). The programs are small Python toys for learning; real systems use a vetted library.

## Three objects that look random {#three}

The three objects differ in what the adversary gets to see.

- A **pseudorandom generator** (PRG) takes a short uniform seed and returns a longer string. The adversary sees one output and must decide whether it came from the generator or was drawn uniformly.
- A **pseudorandom function** (PRF), written $F_k$, takes a key $k$ and an input. The adversary asks for $F_k(x)$ at inputs of its choice and must decide whether it is talking to $F_k$ or to a function chosen uniformly from all functions with the same input and output lengths.
- A **pseudorandom permutation** (PRP) is a keyed function that is a permutation for every key and can be inverted with the key. The adversary must tell it apart from a uniformly chosen permutation. Practitioners call a PRP a block cipher.

Each has its standard job. A PRG stretches a key into a keystream, which is how stream ciphers work. A PRF gives encryption that resists [chosen-plaintext attacks](/indistinguishability-and-unforgeability#ind-cpa), and it gives MACs. A PRP is a PRF that can also be run backwards, which decryption needs. No one can prove that a particular function such as AES is a PRP. The practice is to assume it, to attack AES as hard as possible, and to prove everything else from that one assumption.

## Pseudorandom generators {#prg}

> [!DEFINITION] Pseudorandom generator
> A deterministic polynomial-time function $G : \{0,1\}^\lambda \to \{0,1\}^{\ell(\lambda)}$ with $\ell(\lambda) > \lambda$ is a PRG if, for every efficient distinguisher $D$, the advantage
>
> $$
> \begin{aligned}
> \mathrm{Adv}^{\mathrm{PRG}}_G(D) = \bigl|&\Pr[D(G(s)) = 1] \\
> &- \Pr[D(r) = 1]\bigr|
> \end{aligned}
> $$
>
> is [negligible](/security-games#negligible) in $\lambda$, where $s$ is a uniform $\lambda$-bit seed and $r$ is a uniform $\ell$-bit string.

The distinguisher is a statistical test. It receives a string and outputs one bit, 1 for "this came from $G$" and 0 for "this is uniform". The definition asks that every efficient test behave almost the same way on both kinds of input.

The output of a PRG is far from uniform as a distribution, and the definition holds all the same. With $\lambda = 128$ and $\ell = 256$ there are only $2^{128}$ seeds, so $G$ reaches at most $2^{128}$ of the $2^{256}$ strings of its output length, a fraction of $2^{-128}$. A distinguisher with unlimited time could list the image of $G$ and output 1 exactly on it. It would say 1 on every output of $G$ and on at most a $2^{-128}$ fraction of uniform strings, an advantage of at least $1 - 2^{-128}$. Pseudorandomness is a promise about efficient distinguishers only: the difference between the distributions is there, and computation hides it.

## Why a generator must stretch {#stretch}

Suppose the output were no longer than the seed, $\ell = \lambda$. A deterministic map from $\lambda$ bits to $\lambda$ bits gives a uniform output exactly when it is a bijection. If it is not, some output has two preimages and some other output has none, so the result is not uniform. If it is, the map returns a uniform string of the length we started with, and the seed itself would have served as well.

With $\ell = 2\lambda$, a $\lambda$-bit key encrypts a $2\lambda$-bit message by XOR with $G(k)$, and the [next chapter](/perfect-secrecy-and-stream-ciphers#prg-cipher) proves that this stream cipher is secure when $G$ is a PRG. Even one extra bit is enough in principle. Run $G$, output its extra bit, feed the other $\lambda$ bits back in as the next seed, and repeat; a hybrid argument shows that $p$ rounds lose at most a factor $p$ in advantage, so any polynomial expansion is reachable.

The map $G(s) = s \,\|\, s$, which writes the seed twice, doubles the length, and each half on its own is uniform. It is still not a PRG. The test

$$D(z) = \begin{cases} 1 & \text{if the two halves of } z \text{ are equal,} \\ 0 & \text{otherwise} \end{cases}$$

outputs 1 on every output of $G$. On a uniform $2\lambda$-bit string the right half equals the left half with probability $2^{-\lambda}$, so the advantage is $1 - 2^{-\lambda}$, as large as an advantage can be up to a negligible term. Uniform pieces do not make a uniform whole: the output must look random as one joint string.

The program checks this by exact counting with an 8-bit seed, small enough to list every seed and every 16-bit string.

```python title="ss_test.py"
# G(s) = s || s doubles the seed but is not a PRG. The test D(z) asks whether
# the two halves of z are equal. Exact counts for an 8-bit seed.
# A toy for learning; real systems use a vetted cryptographic library.
from fractions import Fraction as F

LAM = 8                                   # seed length in bits
MASK = 2**LAM - 1


def G(s):                                 # the 16-bit string s || s
    return (s << LAM) | s


def D(z):                                 # 1 if the left half equals the right half
    return (z >> LAM) == (z & MASK)


seeds = range(2**LAM)                     # every seed, each equally likely
strings = range(2**(2 * LAM))             # every 16-bit string
p_G = F(sum(D(G(s)) for s in seeds), 2**LAM)
p_R = F(sum(D(z) for z in strings), 2**(2 * LAM))
print(f"Pr[D(G(s)) = 1] = {p_G}")
print(f"Pr[D(r) = 1]    = {p_R}")
print(f"advantage       = {p_G - p_R} = {float(p_G - p_R)}")
print(f"G reaches {len({G(s) for s in seeds})} of the {2**(2 * LAM)} strings")
```

```text output-of="ss_test"
Pr[D(G(s)) = 1] = 1
Pr[D(r) = 1]    = 1/256
advantage       = 255/256 = 0.99609375
G reaches 256 of the 65536 strings
```

The advantage is $1 - 2^{-8}$. The last line is the counting argument of the previous section in miniature: the generator reaches one string in every 256.

Practical PRGs come in two kinds. A block cipher in counter mode encrypts the numbers $1, 2, 3, \dots$ under the seed as key, and dedicated stream ciphers such as ChaCha20, the subject of a later chapter, produce a keystream directly.

<Quiz id="q1" />

## Generators from one-way functions {#owf}

PRGs can be built from a weaker assumption. A **one-way function** $f$ can be evaluated quickly but resists inversion: given $f(x)$ for a uniform $x$, no efficient algorithm finds any preimage except with negligible probability. Any $x'$ with $f(x') = f(x)$ counts as a success, so the inverter need not recover $x$ itself.

A one-way function may still leak much of its input. If $f$ is one-way, so is $f'(x, y) = (f(x), y)$, which shows half of its input in the clear. To get pseudorandom bits out of $f$, we need a bit of $x$ that $f(x)$ hides completely.

> [!DEFINITION] Hard-core predicate
> A predicate $b$ is hard-core for $f$ if $b(x)$ is easy to compute from $x$, but no efficient algorithm given $f(x)$, for a uniform $x$, guesses $b(x)$ with probability more than $1/2$ plus a negligible amount.

Goldreich and Levin showed in 1989 that every one-way function has a hard-core predicate after a small change. Take a second string $r$ of the same length $n$ as $x$ and let $g(x, r) = (f(x), r)$, which is one-way when $f$ is. The inner product of $x$ and $r$ modulo 2,

$$b(x, r) = x_1 r_1 \oplus x_2 r_2 \oplus \cdots \oplus x_n r_n,$$

is hard-core for $g$. For $x = 1011$ and $r = 0110$ the bitwise products are $0, 0, 1, 0$, so $b(x, r) = 1$.

When $f$ is a one-way permutation this gives a PRG at once:

$$G(x, r) = \bigl(f(x),\ r,\ b(x, r)\bigr).$$

For uniform $x$ and $r$, the first two parts are uniform because $f$ is a bijection, and the last bit looks uniform because it is hard-core. With 4-bit $x$ and $r$, the 8 seed bits become 9 output bits, and iteration stretches further.

An arbitrary one-way function may not be a permutation and may lose entropy, which makes the construction much harder. Håstad, Impagliazzo, Levin and Luby proved in 1999 that it can still be done: if a one-way function exists, a PRG exists, and iterating their generator gives any polynomial expansion. The converse is easy. A PRG $G$ that doubles its input is one-way, because an inverter would find preimages for outputs of $G$ but almost never for uniform strings, most of which have no preimage at all.

## The next-bit test {#next-bit}

A natural requirement for random-looking bits is that nobody can predict the next one. Call $G$ **next-bit unpredictable** if, for every position $i$, no efficient predictor that sees the first $i$ output bits guesses bit $i+1$ with probability more than $1/2$ plus a negligible amount. Yao proved in 1982 that this property is equivalent to being a PRG.

One direction is a direct reduction. Suppose a predictor $P$ is right with probability $1/2 + \varepsilon$ at position $i+1$. The distinguisher runs $P$ on the first $i$ bits of its input $z$ and outputs 1 if the guess equals $z_{i+1}$. On outputs of $G$ this happens with probability $1/2 + \varepsilon$. On a uniform string, bit $i+1$ is independent of the bits before it, so it happens with probability exactly $1/2$. The advantage is $\varepsilon$.

A generator that makes every third bit the XOR of the two before it is predicted with certainty at positions 3, 6, 9 and so on. There $\varepsilon = 1/2$, and the distinguisher has advantage $1/2$.

> [!DEEPER] Going deeper
> The other direction, unpredictable implies pseudorandom, is a hybrid argument over the $\ell$ output bits. Suppose $D$ distinguishes $G(s)$ from a uniform $r$ with advantage $\delta$. Hybrid $H_j$ takes its first $j$ bits from $G(s)$ and the remaining $\ell - j$ bits uniformly, so $H_0$ is uniform and $H_\ell$ is $G(s)$. Some neighbouring pair $H_j$, $H_{j+1}$ is distinguished with advantage at least $\delta/\ell$, and the two differ only in bit $j+1$. The predictor for that bit takes the first $j$ bits of $G(s)$, appends a random guess $c$ and random bits, runs $D$, and outputs $c$ if $D$ says 1 and the other bit if $D$ says 0. Writing $p_{j}$ for $\Pr[D(H_j) = 1]$, a short calculation gives success probability $1/2 + p_{j+1} - p_j$, which is $1/2 + \delta/\ell$ when $D$'s answers are read the right way round. An advantage of $0.2$ over $\ell = 100$ bits thus predicts some bit with probability at least $0.502$.

<Quiz id="q2" />

## Pseudorandom functions {#prf}

A PRG gives one long string. Many tasks need random-looking values on demand, indexed by an input: keystream block number 1000, or a tag for one particular message. A random function would serve. It is a table that gives each of the $2^n$ inputs an independent uniform $m$-bit value, and writing it down takes $m \cdot 2^n$ bits. For $n = m = 8$ that is 2048 bits; for $n = m = 128$, the size of an AES block, it is $2^{135}$ bits. A PRF replaces the table with a $\lambda$-bit key and an algorithm.

> [!DEFINITION] Pseudorandom function
> A keyed function $F : \{0,1\}^\lambda \times \{0,1\}^n \to \{0,1\}^m$, computable in polynomial time, is a PRF if, for every efficient $D$,
>
> $$
> \begin{aligned}
> \mathrm{Adv}^{\mathrm{PRF}}_F(D) = \bigl|&\Pr[D^{F_k} = 1] \\
> &- \Pr[D^{f} = 1]\bigr|
> \end{aligned}
> $$
>
> is negligible. Here $k$ is a uniform key, $f$ is chosen uniformly from $\mathrm{Func}(n, m)$, the set of all functions from $n$-bit strings to $m$-bit strings, and $D^{\mathcal O}$ means that $D$ may query the oracle $\mathcal O$ at inputs of its choice.

$\mathrm{Func}(n, m)$ holds $2^{m \cdot 2^n}$ functions and there are only $2^\lambda$ keys, so the functions $F_k$ form a tiny, structured subset. The definition says that no efficient strategy of queries finds the structure.

The oracle matters. $D$ never sees $k$, only answers to its queries, which is how PRFs are used: an attacker watching a protocol sees tags and keystream and never the key. A distinguisher that could read the key would win at once by computing $F_k$ at one point and comparing. Arguments about PRFs therefore query the function and never inspect its code or key.

A random function is easier to simulate than to store. The table starts empty, each new query gets a fresh uniform value, and repeated queries get the stored value. This **lazy sampling** gives answers with exactly the same distribution as a table filled in advance.

The keyed function $F_k(x) = k \oplus x$ shows how a distinguisher uses its oracle. Whatever $k$ is, $F_k(0) \oplus F_k(1) = 0 \oplus 1 = 1$. A distinguisher that queries 0 and 1 and outputs 1 when the answers XOR to 1 always outputs 1 against $F_k$, and against a random function only with probability $2^{-n}$. The program plays this game 10,000 times in each world with 8-bit inputs, then plays the same distinguisher against the first byte of HMAC-SHA256.

```python title="prf_game.py"
# The PRF game: the distinguisher gets an oracle, never the key. It queries
# 0 and 1 and says "real" when the two answers XOR to 1. Inputs are 8 bits.
# A toy for learning; real systems use a vetted cryptographic library.
import hashlib, hmac, random

N, GAMES = 8, 10000
rng = random.Random(2026)                 # fixed seed: the same output every run


def random_function():                    # lazy sampling: a fresh value per new input
    table = {}
    return lambda x: table.setdefault(x, rng.randrange(2**N))


def xor_prf():                            # F_k(x) = k XOR x with a random 8-bit key
    k = rng.randrange(2**N)
    return lambda x: k ^ x


def hmac_prf():                           # first byte of HMAC-SHA256 under a random key
    k = rng.randbytes(16)
    return lambda x: hmac.new(k, bytes([x]), hashlib.sha256).digest()[0]


def D(f):
    return f(0) ^ f(1) == 1


for name, real in [("k XOR x", xor_prf), ("HMAC-SHA256", hmac_prf)]:
    p1 = sum(D(real()) for _ in range(GAMES)) / GAMES
    p0 = sum(D(random_function()) for _ in range(GAMES)) / GAMES
    print(f"{name:11}  real {p1:.4f}  random {p0:.4f}  advantage {abs(p1 - p0):.4f}")
```

```text output-of="prf_game"
k XOR x      real 1.0000  random 0.0031  advantage 0.9969
HMAC-SHA256  real 0.0045  random 0.0038  advantage 0.0007
```

Against $k \oplus x$ the measured advantage is close to the exact $1 - 2^{-8} \approx 0.9961$. Against HMAC the test finds nothing: both worlds say 1 in about one game out of 256, and the small difference is sampling noise.

<Quiz id="q3" />

## What a PRF is used for {#prf-uses}

Three uses cover most of practice.

- **Keystream.** Counter mode evaluates $F_k(1), F_k(2), \dots, F_k(\ell)$ and concatenates the answers. This is a PRG built from a PRF. Anyone who could tell the output from uniform could tell $F_k$ from a random function, whose values at $\ell$ distinct inputs are independent and uniform.
- **MACs.** The tag of a message $x$ of fixed length is $F_k(x)$. A forgery is a correct value of $F_k$ at a new input, and against a random function a guess is right with probability $2^{-m}$.
- **Key derivation.** One master key gives many independent-looking keys, such as $F_k(\text{"encryption"})$ and $F_k(\text{"authentication"})$. HKDF, the key-derivation function of RFC 5869 that TLS 1.3 uses, does this with HMAC.

HMAC-SHA256 with a secret key is the usual choice when inputs vary in length, and it is assumed to be a PRF. AES, viewed as a function from 128 bits to 128 bits, is assumed to be both a PRF and a PRP; the [switching lemma](#switching) explains why those two assumptions fit together.

The program uses HMAC-SHA256 in two of these roles. It reproduces the first HKDF test case of RFC 5869, then stretches a 128-bit seed into 1024 bits in counter mode.

<details><summary>Program and output: HKDF and a counter-mode generator from HMAC-SHA256</summary>

```python title="prf_uses.py"
# Two uses of one PRF, HMAC-SHA256: a counter-mode generator and HKDF.
# A toy for learning; real systems use a vetted cryptographic library.
import hashlib, hmac


def F(k, x):                              # the PRF
    return hmac.new(k, x, hashlib.sha256).digest()


def prg(k, blocks):                       # G(k) = F_k(1) || F_k(2) || ...
    return b"".join(F(k, i.to_bytes(4, "big")) for i in range(1, blocks + 1))


def hkdf(salt, ikm, info, length):        # RFC 5869: extract, then expand
    prk, t, okm = F(salt, ikm), b"", b""
    for i in range(1, -(-length // 32) + 1):
        t = F(prk, t + info + bytes([i]))
        okm += t
    return okm[:length]


okm = hkdf(bytes(range(13)), bytes([11] * 22), bytes(range(0xF0, 0xFA)), 42)
assert okm.hex() == ("3cb25f25faacd57a90434f64d0362f2a2d2d0a90cf1a5a4c5db0"
                     "2d56ecc4c5bf34007208d5b887185865")   # RFC 5869, test case 1
print("HKDF matches RFC 5869 test case 1")

seed = bytes(range(16))                   # a 128-bit seed
out = prg(seed, 4)
print(f"seed {8 * len(seed)} bits -> {8 * len(out)} bits of output")
print("first 32 bytes:", out[:32].hex())
```

```text output-of="prf_uses"
HKDF matches RFC 5869 test case 1
seed 128 bits -> 1024 bits of output
first 32 bytes: ec6c7a112dcc9f8b3dc1461b60f850577334721e454c6dd967ef5bc6424bf329
```

</details>

## Longer inputs {#domain-extension}

AES takes exactly 128 bits, while messages are long and vary in length. A PRF on short inputs of one length has to be extended to long inputs, and there are two standard ways.

**Chaining.** Split the message into $n$-bit blocks $m_1, \dots, m_\ell$ and compute

$$y_0 = 0^n, \qquad y_i = F_k(y_{i-1} \oplus m_i),$$

with output $y_\ell$. This is CBC-MAC. For messages of one fixed number of blocks it is a PRF. For messages of varying length it fails after a single query. Ask for the tag $t = F_k(m)$ of a one-block message $m$. The two-block message $m \,\|\, (m \oplus t)$ then has the tag $F_k(t \oplus m \oplus t) = F_k(m) = t$, which the attacker already holds.

```python title="cbc_forge.py"
# CBC-MAC chains a 16-byte PRF over the blocks of a message. For messages of
# one fixed length it is a PRF; with variable length, one tag gives a forgery.
# A toy for learning; real systems use a vetted cryptographic library.
import hashlib, hmac, os


def F(k, x):                              # the block PRF: 16 bytes in, 16 out
    return hmac.new(k, x, hashlib.sha256).digest()[:16]


def xor(a, b):
    return bytes(x ^ y for x, y in zip(a, b))


def cbc_mac(k, msg):                      # y_0 = 0, y_i = F_k(y_(i-1) XOR m_i)
    y = bytes(16)
    for i in range(0, len(msg), 16):
        y = F(k, xor(y, msg[i:i + 16]))
    return y


k = os.urandom(16)                        # the attacker never sees k
m = b"PAY BOB 100 EUR."                   # one block, 16 bytes
t = cbc_mac(k, m)                         # the only tag the attacker asks for
forged = m + xor(m, t)                    # two blocks, never queried
print(f"queried 1 message of {len(m)} bytes, forged one of {len(forged)} bytes")
print("the old tag verifies on the new message:", cbc_mac(k, forged) == t)
```

```text output-of="cbc_forge"
queried 1 message of 16 bytes, forged one of 32 bytes
the old tag verifies on the new message: True
```

The fixes either bind the length into the computation, for example by encoding it in the first block, or treat the last block differently with an extra derived key, as CMAC does. A later chapter on MACs builds them.

**Hashing.** Compress the message with a collision-resistant hash $H$ first and apply the PRF to the digest, $F_k(H(m))$. If $F$ is a PRF and $H$ is collision resistant, this is a PRF on long inputs, because two different queries reach the same input of $F$ only through a collision of $H$. HMAC refines the idea by nesting two keyed hash calls, so the hash itself plays the role of the short-input PRF. The [chapter on unforgeability](/indistinguishability-and-unforgeability#length-extension) showed why the simpler $H(k \,\|\, m)$ fails, and the hardware-security series takes [HMAC](/hashes-macs-and-lightweight-aead) apart.

## The GGM tree {#ggm}

A PRG gives one string, while a PRF answers any of $2^n$ questions. In 1986 Goldreich, Goldwasser and Micali turned any length-doubling PRG into a PRF. Write the generator as $G(s) = G_0(s) \,\|\, G_1(s)$ with halves of $\lambda$ bits each. To evaluate $F_k(x)$ on an $n$-bit input $x = x_1 x_2 \cdots x_n$, start with $s = k$ and, for each bit in turn, replace $s$ by $G_{x_i}(s)$, the left half for a 0 bit and the right half for a 1 bit. The final $s$ is the output.

The picture is a binary tree of depth $n$. The key sits at the root, every node's two children are the halves of $G$ applied to it, and the $2^n$ leaves hold the function values. Evaluating $F_k(101)$ walks right, left, right.

![A binary tree with the key k at the root, nodes s0 and s1 below it, then s00, s01, s10 and s11, and eight leaves s000 to s111. Left edges are labelled 0 and right edges 1. The path for the input 101 is highlighted: from k right to s1, left to s10, and right to the leaf s101. A note says that each node s is expanded by G into a left and a right half, and that bit 0 keeps the left half and bit 1 the right.](figures/ggm-tree.svg)

*Figure 1. The GGM tree for 3-bit inputs, with the path that computes the value at 101.*

The program uses SHA-256 on 16-byte strings as a stand-in for a length-doubling generator. It prints the nodes $s_1$, $s_{10}$ and $s_{101}$ of the highlighted path, checks that the eight leaves differ, and counts the generator calls for a 128-bit input.

```python title="ggm.py"
# The GGM construction: a PRF built from a length-doubling PRG, with one
# PRG call per input bit. SHA-256 (16 bytes in, 32 out) stands in for the PRG.
# A toy for learning; real systems use a vetted cryptographic library.
import hashlib

assert hashlib.sha256(b"abc").hexdigest().startswith("ba7816bf8f01cfea")  # FIPS 180-4
calls = 0


def G(s):                                 # 128-bit seed -> 256-bit output
    global calls
    calls += 1
    return hashlib.sha256(s).digest()


def ggm(k, x):                            # F_k(x) for a string of bits x
    s = k
    for bit in x:
        out = G(s)
        s = out[:16] if bit == "0" else out[16:]     # left half for 0, right for 1
    return s


k = bytes(range(16))
for x in ["1", "10", "101"]:
    print(f"x = {x:3}  node {ggm(k, x).hex()[:16]}...")
leaves = {ggm(k, format(i, "03b")) for i in range(8)}
calls = 0
ggm(k, "0" * 128)
print(f"{len(leaves)} distinct leaves at depth 3; a 128-bit input costs {calls} PRG calls")
```

```text output-of="ggm"
x = 1    node 43c69850a3dce5fe...
x = 10   node 1caa352933ac4097...
x = 101  node 2954a29785ee8ea0...
8 distinct leaves at depth 3; a 128-bit input costs 128 PRG calls
```

**Security.** The proof walks through hybrids, one for each of the $n$ levels of the tree. In hybrid $H_i$ the nodes at depth $i$ are uniform and independent, sampled lazily as they are needed, and everything below them is computed with $G$. $H_0$ is the GGM function itself, since its only depth-0 node is the uniform key, and $H_n$ is a random function, since its leaves are uniform. Neighbouring hybrids differ at one level: in $H_i$ the nodes at depth $i+1$ are outputs of $G$ on uniform seeds, and in $H_{i+1}$ they are uniform. A distinguisher for that pair becomes a PRG distinguisher $D'$ that plugs its challenge strings in at depth $i+1$, so

$$\mathrm{Adv}^{\mathrm{PRF}}_F(D) \le n \cdot \mathrm{Adv}^{\mathrm{PRG}}_G(D').$$

The reduction loses a factor of $n$, which for 128-bit inputs costs 7 bits of security, since $128 = 2^7$.

> [!DEEPER] Going deeper
> The PRG distinguisher $D'$ above needs one challenge string for every depth-$(i+1)$ pair the queries reach, up to $q$ of them, all real or all uniform. The single-sample PRG definition covers this through one more hybrid over the $q$ samples, so a fully stated bound is $\mathrm{Adv}^{\mathrm{PRF}}_F(D) \le nq \cdot \mathrm{Adv}^{\mathrm{PRG}}_G(D'')$ for a single-sample distinguisher $D''$. Both factors are polynomial, so the GGM function is a PRF whenever $G$ is a PRG.

GGM is a construction for theory. It costs one PRG call per input bit, 128 calls for a 128-bit input where AES needs one block-cipher call, and its input length is fixed in advance. A shorter input would end at an inner node: the value at 10 is $s_{10}$, and anyone holding it can compute the values at 100 and 101.

<Quiz id="q4" />

## Pseudorandom permutations {#prp}

> [!DEFINITION] Pseudorandom permutation
> A keyed function $E : \{0,1\}^\lambda \times \{0,1\}^n \to \{0,1\}^n$ is a PRP if every $E_k$ is a permutation, both $E_k$ and $E_k^{-1}$ can be computed efficiently with the key, and for every efficient $D$ the advantage $\bigl|\Pr[D^{E_k} = 1] - \Pr[D^{\pi} = 1]\bigr|$ is negligible, where $\pi$ is chosen uniformly from $\mathrm{Perm}(n)$, the set of all $(2^n)!$ permutations of $n$-bit strings.

The efficient inverse is what makes a PRP fit for encryption. A random function from $n$ bits to $n$ bits is almost never a permutation, and even a keyed permutation would be useless for decryption if inverting it meant searching through $2^n$ inputs.

This is exactly a block cipher. AES is a family of permutations on $n = 128$-bit blocks with keys of $\lambda = 128$, 192 or 256 bits. "PRP" is the theorist's name for the security property and "block cipher" the name in applied work and standards, and the standard assumption is that AES is a PRP. Its internals are taken apart in [AES inside out](/aes-inside-out).

When an adversary can query both directions, as in the [chosen-ciphertext game](/indistinguishability-and-unforgeability#ind-cca), the definition has to give it both oracles.

> [!DEFINITION] Strong PRP
> $E$ is a strong PRP if, for every efficient $D$, the advantage $\bigl|\Pr[D^{E_k, E_k^{-1}} = 1] - \Pr[D^{\pi, \pi^{-1}} = 1]\bigr|$ is negligible.

The working assumption for AES is the strong version, and proofs of chosen-ciphertext security for schemes built on a block cipher rely on the stronger property.

## Feistel networks and the Luby-Rackoff theorem {#luby-rackoff}

A PRF need not be invertible, so turning one into a PRP takes a construction. The Feistel network does it. Split a $2n$-bit block into halves $L$ and $R$ and apply rounds

$$L' = R, \qquad R' = L \oplus f(R),$$

each with its own round function $f$. A round is undone without inverting $f$: from $(L', R')$, recover $R = L'$ and then $L = R' \oplus f(L')$. The network is therefore a permutation whatever the round functions are. A later chapter on Feistel networks and DES covers the design.

![Two boxes L0 and R0 at the top. In each of three rounds the right half passes through a round-function box f1, f2 or f3, whose output is XORed into the left half at a circle; the halves then swap sides along crossing lines, giving L1 and R1, then L2 and R2, then L3 and R3. Two lines at the bottom state one round, L-prime = R and R-prime = L XOR f(R), and how to undo it with the same f.](figures/feistel.svg)

*Figure 2. Three Feistel rounds. Each round XORs a function of one half into the other and swaps the halves.*

Luby and Rackoff proved in 1988 that with independent PRFs as round functions, three rounds give a PRP and four rounds give a strong PRP. The attacks on fewer rounds show what each round adds.

- **Two rounds are not a PRP.** The left half of the output is $L \oplus f_1(R)$. Query $(L_1, R)$ and $(L_2, R)$ with the same $R$, and the left halves of the outputs XOR to $L_1 \oplus L_2$. A random permutation does this with probability about $2^{-n}$.
- **Three rounds are not a strong PRP.** Encrypt $(L_1, R)$ to get $(S_1, T_1)$ and $(L_2, R)$ to get $(S_2, T_2)$, then ask the inverse oracle to decrypt $(S_2,\ T_2 \oplus L_1 \oplus L_2)$, which returns some $(L_3, R_3)$. For the three-round network, $R_3 = S_1 \oplus S_2 \oplus R$ every time.

The program runs both tests 1000 times against Feistel networks with HMAC round functions on 64-bit blocks and against a lazily sampled random permutation, and then runs the three-round test against four rounds.

<details><summary>Program and output: Feistel networks against a random permutation</summary>

```python title="feistel.py"
# Feistel networks on 64-bit blocks (two 32-bit halves) with HMAC-SHA256 round
# functions, against a random permutation. Two attacks: two rounds fall to two
# forward queries; three rounds fall once the inverse may be queried.
# A toy for learning; real systems use a vetted cryptographic library.
import hashlib, hmac, random

rng = random.Random(2026)                 # fixed seed: the same output every run
TRIALS = 1000


def feistel(rounds):                      # returns (E, E inverse) under fresh keys
    keys = [rng.randbytes(16) for _ in range(rounds)]
    f = [lambda x, k=k: int.from_bytes(
        hmac.new(k, x.to_bytes(4, "big"), hashlib.sha256).digest()[:4], "big")
        for k in keys]

    def enc(L, R):
        for fi in f:
            L, R = R, L ^ fi(R)
        return L, R

    def dec(L, R):
        for fi in reversed(f):
            L, R = R ^ fi(L), L
        return L, R
    return enc, dec


def random_perm():                        # lazily sampled permutation and inverse
    fwd, bwd = {}, {}

    def new(table, other, x):
        if x not in table:
            y = rng.getrandbits(64)
            while y in other:
                y = rng.getrandbits(64)
            table[x], other[y] = y, x
        return table[x]
    enc = lambda L, R: divmod(new(fwd, bwd, L << 32 | R), 2**32)
    dec = lambda L, R: divmod(new(bwd, fwd, L << 32 | R), 2**32)
    return enc, dec


def two_round_test(enc, dec):             # same R, different L
    (S1, _), (S2, _) = enc(0, 7), enc(1, 7)
    return S1 ^ S2 == 1                   # left outputs differ by L1 XOR L2


def three_round_test(enc, dec):
    L1, L2, R = 0, 1, 7
    S1, T1 = enc(L1, R)
    S2, T2 = enc(L2, R)
    _, R3 = dec(S2, T2 ^ L1 ^ L2)
    return R3 == S2 ^ S1 ^ R


for name, rounds, test in [("2 rounds, forward only", 2, two_round_test),
                           ("3 rounds, with inverse", 3, three_round_test),
                           ("4 rounds, with inverse", 4, three_round_test)]:
    real = sum(test(*feistel(rounds)) for _ in range(TRIALS)) / TRIALS
    ideal = sum(test(*random_perm()) for _ in range(TRIALS)) / TRIALS
    print(f"{name}: Feistel {real:.3f}  random permutation {ideal:.3f}")
```

```text output-of="feistel"
2 rounds, forward only: Feistel 1.000  random permutation 0.000
3 rounds, with inverse: Feistel 1.000  random permutation 0.000
4 rounds, with inverse: Feistel 0.000  random permutation 0.000
```

</details>

Both attacks succeed every time against the networks they target, and the fourth round defeats the inverse attack, as the theorem says it must.

> [!DEEPER] Going deeper
> Why the three-round test works. Write $X = L \oplus f_1(R)$ for the right half after round 1. Three rounds map $(L, R)$ to $S = R \oplus f_2(X)$ and $T = X \oplus f_3(S)$. The two encryptions share $R$, so $X_1 = L_1 \oplus f_1(R)$ and $X_2 = L_2 \oplus f_1(R)$ differ by $L_1 \oplus L_2$. Decrypting $(S_2, T_2 \oplus L_1 \oplus L_2)$ first undoes round 3 to get $T_2 \oplus L_1 \oplus L_2 \oplus f_3(S_2) = X_2 \oplus L_1 \oplus L_2 = X_1$, then undoes round 2 to get $R_3 = S_2 \oplus f_2(X_1) = S_2 \oplus S_1 \oplus R$. The value $f_2(X_1)$ was learned from the first encryption. A fourth round puts $f_4$ between the attacker and $S$, and the cancellation no longer happens.

<Quiz id="q5" />

## Random functions and random permutations {#switching}

AES is assumed to be a PRP, but security proofs for modes such as counter mode are easiest to write for a PRF. The two ideal objects differ in one way only: a random permutation never repeats an output, and a random function sometimes does. Picture an urn holding $2^n$ numbered balls. A random function answers each new query by drawing a ball and putting it back, and a random permutation draws without putting it back. Until the first repeat the two give answers with the same distribution, and repeats are rare while $q$ is much smaller than $2^{n/2}$.

![Two panels, each with four query circles x1 to x4 above eight output boxes numbered 0 to 7. In the upper panel, a random function, the arrows go to 5, 2, 6 and 2, and the two arrows that meet at output 2 are highlighted: x2 and x4 collide. In the lower panel, a random permutation, the arrows go to 5, 2, 6 and 0, four different outputs.](figures/collide.svg)

*Figure 3. Four queries with 3-bit outputs. The function has drawn the value 2 twice; the permutation cannot repeat a value.*

With $n = 3$ and $q = 4$, the probability that a random function repeats a value is $1 - (8 \cdot 7 \cdot 6 \cdot 5)/8^4 = 1 - 1680/4096 \approx 0.59$. It is high because $q$ already exceeds $2^{n/2} \approx 2.8$.

> [!THEOREM] Switching lemma
> Let $\pi$ be a uniform permutation and $f$ a uniform function on $n$-bit strings. For every distinguisher $D$ that makes $q$ queries,
>
> $$\bigl|\Pr[D^{\pi} = 1] - \Pr[D^{f} = 1]\bigr| \le \frac{q(q-1)}{2^{n+1}} < \frac{q^2}{2^{n+1}}.$$

> [!PROOF]
> Let $\mathsf{Coll}$ be the event that two of $f$'s $q$ answers are equal. As long as no collision happens, $f$ answers distinct queries with distinct uniform values, which is exactly how $\pi$ answers, so $D$ behaves the same way in both worlds. By the [difference lemma](/probability-for-cryptographers#difference-lemma) the advantage is at most $\Pr[\mathsf{Coll}]$. The [union bound](/probability-for-cryptographers#union-bound) over the $q(q-1)/2$ pairs of answers, each pair equal with probability $2^{-n}$, gives $\Pr[\mathsf{Coll}] \le q(q-1)/2^{n+1}$.

> [!DEEPER] Going deeper
> The phrase "as long as no collision happens" hides a subtlety: an adaptive $D$ chooses its next query from earlier answers, and conditioning on a future event can change those answers' distribution. Bellare and Rogaway gave a careful proof in 2006 with two games that share their coins. Both answer every new query with a fresh uniform value, and the permutation game alone redraws a value that was already used, so the games behave identically until that bad event, whose probability is at most $q(q-1)/2^{n+1}$.

The distinguisher that outputs 1 when it sees a repeated answer comes close to the bound. The program runs it with $n = 8$ and $q = 20$, where the bound is weak, and compares the measured advantage with the exact collision probability.

<details><summary>Program and output: repeated answers from a function and a permutation</summary>

```python title="switching.py"
# Random function versus random permutation on 8-bit values, q = 20 queries.
# The distinguisher says "function" exactly when it sees a repeated output.
# A toy for learning; real systems use a vetted cryptographic library.
import random
from fractions import Fraction as F

N, Q, GAMES = 8, 20, 100000
rng = random.Random(2026)                 # fixed seed: the same output every run

no_coll = F(1)
for i in range(Q):                        # exact Pr[no collision among q outputs]
    no_coll *= F(2**N - i, 2**N)
exact = 1 - no_coll
bound = F(Q * (Q - 1), 2**(N + 1))

func = sum(len({rng.randrange(2**N) for _ in range(Q)}) < Q for _ in range(GAMES))
perm = sum(len(set(rng.sample(range(2**N), Q))) < Q for _ in range(GAMES))
print(f"seen in {GAMES} games: function {func / GAMES:.4f}, permutation {perm / GAMES:.4f}")
print(f"exact advantage {float(exact):.4f}")
print(f"switching bound q(q-1)/2^(n+1) = {bound} = {float(bound):.4f}")
crude = F(Q * Q, 2**(N + 1))
print(f"cruder bound q^2/2^(n+1) = {crude} = {float(crude)}")
```

```text output-of="switching"
seen in 100000 games: function 0.5321, permutation 0.0000
exact advantage 0.5332
switching bound q(q-1)/2^(n+1) = 95/128 = 0.7422
cruder bound q^2/2^(n+1) = 25/32 = 0.78125
```

</details>

The measured and exact advantages agree at about 0.53. The bound of about 0.74 is loose but of the right size, and with 20 queries into 256 values a repeat is already more likely than not.

## How much data one key may take {#numbers}

Put the switching lemma together with the PRP assumption. AES is close to a random permutation, which is close to a random function, so by the triangle inequality, for every distinguisher making $q$ queries,

$$\mathrm{Adv}^{\mathrm{PRF}}_{\mathrm{AES}}(D) \le \mathrm{Adv}^{\mathrm{PRP}}_{\mathrm{AES}}(D) + \frac{q^2}{2^{129}}.$$

Proofs of counter mode and of GCM use this bound to treat AES as a random function, which is honest as long as the birthday term stays small. The table evaluates $q^2/2^{n+1}$ for a few cases.

| block size $n$ | queries $q$ | $q^2/2^{n+1}$ |
|---|---|---|
| 128 | $2^{32}$ | $2^{-65}$ |
| 128 | $2^{48}$ | $2^{-33}$ |
| 64 | $2^{32}$ | $1/2$ |
| 8 | 20 | about 0.78 |

For AES the term stays negligible far beyond any realistic amount of data, and it approaches 1 only near $2^{64}$ queries. For a 64-bit block it reaches $1/2$ after $2^{32}$ blocks, which is $2^{35}$ bytes or 32 GiB, an amount that a busy VPN tunnel or a long-lived HTTPS connection can send under one key. Triple DES and Blowfish have 64-bit blocks, and this is why they are obsolete: the bound offers no protection at that volume, and the [Sweet32 attack](/probability-for-cryptographers#birthday-in-practice) turned block collisions into recovered plaintext. Modern block ciphers use $n \ge 128$.

<Quiz id="q6" />

## How the three are related {#existence}

![A box for one-way functions at the top left has an arrow labelled HILL down to a PRG box. A row of three boxes, PRG, PRF and PRP, is joined by curved arrows: above, GGM tree from PRG to PRF and Luby-Rackoff from PRF to PRP; below, counter mode from PRF back to PRG and, dashed, switching lemma from PRP back to PRF. A note says that solid arrows are constructions and the dashed one holds up to a birthday term.](figures/relations.svg)

*Figure 4. Constructions between the primitives. The dashed arrow says that a PRP already is a PRF, up to the birthday term.*

Each arrow in Figure 4 is a result from this chapter.

- A one-way function gives a PRG (Håstad, Impagliazzo, Levin and Luby).
- A PRG gives a PRF (the GGM tree), and a PRF gives a PRG by evaluation at a few fixed inputs, as counter mode does.
- A PRF gives a PRP, and even a strong PRP (Luby-Rackoff, with three or four Feistel rounds).
- A PRP is a PRF up to $q^2/2^{n+1}$ (the switching lemma).

Since a PRG is itself one-way, one-way functions, PRGs, PRFs and PRPs all exist if any one of them does. Two consequences follow. If AES were broken tomorrow, every construction in this chapter could be rebuilt from another candidate one-way function or PRF, with the same proofs. And if one-way functions did not exist, no encryption scheme with a key shorter than its messages could be secure, whether or not the attacker has a quantum computer.

| primitive | the adversary sees | compared with | used for |
|---|---|---|---|
| PRG | one output $G(s)$ | a uniform string | stream ciphers |
| PRF | answers of $F_k$ | a random function $f$ | counter mode, MACs, key derivation |
| PRP | answers of $E_k$, and of $E_k^{-1}$ for a strong PRP | a random permutation $\pi$ | block ciphers |

<Quiz id="q7" />

## An exercise: a 64-bit cipher on a fast link {#exercise}

An old device encrypts a link in counter mode with a 64-bit block cipher. It changes its key before the birthday term $q^2/2^{65}$ passes $2^{-20}$. How many blocks may it encrypt under one key, how many megabytes is that, and how often must it change keys when it sends 100 megabytes per second?

> [!SOLUTION] Show solution
> 1. The condition $q^2/2^{65} \le 2^{-20}$ means $q^2 \le 2^{45}$, so $q \le 2^{22.5}$.
> 2. $2^{22.5}$ is about 5.93 million blocks. At 8 bytes per block that is about 47.5 million bytes, or 47.5 MB.
> 3. At 100 MB per second the device sends that much in about 0.47 seconds, so it must change keys about twice a second.
> 4. With a 128-bit block the same rule gives $q^2 \le 2^{109}$, so $q \le 2^{54.5}$ blocks of 16 bytes, about $4.1 \times 10^{17}$ bytes per key, which no link will exhaust.

The [next chapter](/perfect-secrecy-and-stream-ciphers) starts from the one-time pad, which needs no assumption at all, and then uses a PRG to shrink its key.

## Sources {#sources}

- Goldreich, Goldwasser and Micali, "How to Construct Random Functions", Journal of the ACM 33(4), 1986.
- Goldreich and Levin, "A Hard-Core Predicate for All One-Way Functions", STOC 1989.
- Håstad, Impagliazzo, Levin and Luby, "A Pseudorandom Generator from Any One-Way Function", SIAM Journal on Computing 28(4), 1999.
- Yao, "Theory and Applications of Trapdoor Functions", FOCS 1982.
- Luby and Rackoff, "How to Construct Pseudorandom Permutations from Pseudorandom Functions", SIAM Journal on Computing 17(2), 1988.
- Bellare and Rogaway, "The Security of Triple Encryption and a Framework for Code-Based Game-Playing Proofs", EUROCRYPT 2006.
- Impagliazzo and Luby, "One-Way Functions Are Essential for Complexity Based Cryptography", FOCS 1989.
- NIST FIPS 197, *Advanced Encryption Standard*, 2001.
- NIST FIPS 180-4, *Secure Hash Standard*, 2015.
- NIST SP 800-38B, "Recommendation for Block Cipher Modes of Operation: The CMAC Mode for Authentication", 2005.
- NIST SP 800-67 Rev. 2, *Recommendation for the Triple Data Encryption Algorithm Block Cipher*, 2017.
- Krawczyk and Eronen, RFC 5869, *HMAC-based Extract-and-Expand Key Derivation Function (HKDF)*, 2010.
- Rescorla, RFC 8446, *The Transport Layer Security (TLS) Protocol* (TLS 1.3), 2018.
- Schneier, "Description of a New Variable-Length Key, 64-Bit Block Cipher (Blowfish)", Fast Software Encryption 1993.
