---
title: "Block Ciphers and Substitution-Permutation Networks"
slug: "block-ciphers-and-spn"
date: "2026-12-24"
updated: "2026-12-24"
description: "What a block cipher is as a mathematical object, how its security is measured as a pseudorandom permutation, why the block size limits how much data one key may encrypt, and how a substitution-permutation network builds such a cipher from S-boxes, a mixing layer and round keys."
tags: [cryptography, block-ciphers, pseudorandom-permutation, birthday-bound, sweet32, spn, s-box, differential-cryptanalysis, slide-attack]
series: "cryptography"
series_order: 17
teaches: [block-cipher-definition, pseudorandom-permutation, strong-pseudorandom-permutation, ideal-cipher-model, prp-prf-switching-lemma, block-size-birthday-bound, confusion-and-diffusion, substitution-permutation-network, s-box-criteria, difference-distribution-table, linear-approximation-table, branch-number, mds-matrix, avalanche-effect, wide-trail-strategy, key-schedule, slide-attack, key-whitening]
mentions: [pseudorandom-function, ggm-construction, ctr-mode, cbc-mode, padding-oracle, birthday-paradox, aes, des, feistel-network]
prerequisites: [pseudorandomness, security-games, chacha20]
merged_from: []
---

Every HTTPS connection, every encrypted laptop disk and every WPA2 or WPA3 Wi-Fi link runs a block cipher, nearly always AES. A block cipher takes a block of fixed size, 128 bits for AES, and a secret key, and returns another block of the same size. This chapter answers two questions about it. What exactly is this object, and what does it mean for it to be secure? And how do designers build one that deserves that name?

The first half treats the block cipher as a keyed permutation, measures its security with the pseudorandom-permutation game, and shows why the block size, quite apart from the key size, caps how much data one key may protect. The second half builds the cipher itself from Shannon's two ingredients, confusion and diffusion, ending with a 16-bit toy that you can encrypt by hand. The chapter assumes the [security games](/security-games) and [pseudorandom functions](/pseudorandomness) of earlier chapters. The Python programs are small models written for learning; real systems should use a vetted cryptographic library.

## A keyed family of permutations {#definition}

Informally, a block cipher is a box with two inputs and one output. You give it an $n$-bit plaintext block $m$ and a $\kappa$-bit key $k$, and it returns an $n$-bit ciphertext block $c$. The box is deterministic, so the same key and block always give the same output. With the key in hand you can run it backwards and get $m$ from $c$.

Fix the key and look at what is left: a function from $n$-bit strings to $n$-bit strings that can be undone. A function on a finite set that can be undone is a bijection, and a bijection from a finite set to itself is a **permutation**: it reorders the $2^n$ possible blocks. A block cipher is therefore a family of permutations, one for each key.

> [!DEFINITION] Block cipher
> Fix a block length $n$ and a key length $\kappa$. A block cipher consists of two algorithms
> $$E, D : \{0,1\}^\kappa \times \{0,1\}^n \to \{0,1\}^n$$
> such that for every key $k$:
> 1. $E_k = E(k, \cdot)$ is a bijection on $\{0,1\}^n$;
> 2. $D_k(E_k(m)) = m$ for every block $m$;
> 3. both $E$ and $D$ run in polynomial time.

The three conditions say that encryption loses no information, that decryption is correct, and that both are efficient. We write $E_k(m)$ for $E(k, m)$ and $D_k(c)$ for $D(k, c)$; some books write $\mathrm{Enc}_k$ and $\mathrm{Dec}_k$. The set of all permutations of $\{0,1\}^n$ is called $\mathrm{Perm}(n)$, and each $E_k$ is one member of it.

Why insist on permutations? Suppose $E_k$ sent two different plaintexts $m_1 \ne m_2$ to the same ciphertext $c$. The receiver who sees $c$ cannot tell which was sent, so no $D_k$ can be correct for both. Injectivity is forced by correctness, and an injective map from a finite set to itself is automatically a bijection.

A block cipher on its own is not yet an encryption scheme. It handles one block, and because it is deterministic, encrypting the same block twice gives the same ciphertext, which already tells an eavesdropper something. The chapter on [indistinguishability](/indistinguishability-and-unforgeability) showed that no deterministic scheme meets IND-CPA security. Real messages are long and repetitive, so a **mode of operation** wraps the cipher, adding randomness or a counter and chaining blocks together. Modes get their own chapters later in the series.

**Block ciphers and stream ciphers.** A stream cipher such as [ChaCha20](/chacha20) expands a short key into a long keystream and XORs it with the plaintext. A block cipher permutes one block under a key. The two meet in counter (CTR) mode, which uses the blocks

$$E_k(0),\; E_k(1),\; E_k(2),\; \dots$$

as a keystream and so turns any block cipher into a stream cipher. The [pseudorandomness chapter](/pseudorandomness) built a pseudorandom function from a pseudorandom generator (the GGM construction), and the [next chapter](/feistel-networks-and-des) turns a pseudorandom function into a pseudorandom permutation. Block ciphers are the more versatile primitive in practice: one AES core can encrypt, compute a MAC and derive keys.

<Quiz id="q1" />

## Counting permutations {#counting}

How many permutations of $n$-bit blocks are there? The first block can go to any of $2^n$ places, the second to any of the $2^n - 1$ that remain, and so on, so

$$|\mathrm{Perm}(n)| = (2^n)!\,.$$

For $n = 2$ there are 4 blocks and $4! = 24$ permutations. For a 4-bit block there are 16 blocks and

$$16! = 20{,}922{,}789{,}888{,}000 \approx 2^{44.25}$$

permutations. For $n = 128$ the count is astronomically large. Even writing down one particular permutation, as a table of $2^{128}$ outputs of 128 bits each, takes about $2^{128} \cdot 128 = 2^{135}$ bits. Naming it more cleverly saves almost nothing: by Stirling's formula, $\log_2\bigl((2^{128})!\bigr)$ is about $2^{134.98}$.

```python title="count.py"
# How many permutations of n-bit blocks are there, and how long is the name of one?
import itertools
import math

# n = 2: four possible blocks, small enough to list every ordering.
perms = list(itertools.permutations(range(4)))
print("n = 2:", len(perms), "permutations, one of them is", perms[9])

# n = 4: sixteen blocks, so 16! orderings.
f16 = math.factorial(16)
print("n = 4:", f"{f16:,}", "permutations, about 2 **", round(math.log2(f16), 2))

# n = 128: naming one permutation takes log2((2^128)!) bits.
# lgamma(x + 1) is ln(x!), and it works for huge x in floating point.
bits = math.lgamma(2.0 ** 128 + 1) / math.log(2)
print("n = 128: about 2 **", round(math.log2(bits), 2), "bits to name one")
print("n = 128: the sum 2**128 * 128 is 2 **", math.log2(2 ** 128 * 128))
```

```text id="count-out"
n = 2: 24 permutations, one of them is (1, 2, 3, 0)
n = 4: 20,922,789,888,000 permutations, about 2 ** 44.25
n = 128: about 2 ** 134.98 bits to name one
n = 128: the sum 2**128 * 128 is 2 ** 135.0
```

The permutation the program prints for $n = 2$ sends block 0 to 1, 1 to 2, 2 to 3 and 3 to 0.

A key of $\kappa$ bits can select at most $2^\kappa$ of these permutations. AES-256 has $2^{256}$ keys, an unimaginably small fraction of the $(2^{128})!$ permutations of a 128-bit block. This does no harm, because security does not require the cipher to reach every permutation. It requires that a permutation chosen by a random key cannot be told apart from one chosen uniformly from all of them. The next section makes that precise.

<Quiz id="q2" />

## The PRP game {#prp}

The security notion for a block cipher follows the pattern of the [security games](/security-games): a challenger and an adversary play, and we measure how much better than a coin flip the adversary does.

![The PRP game drawn as two boxes. On the left the challenger picks a random bit b, a random key k and a uniformly random permutation pi. On the right the adversary A sends queries x1, x2 and so on across to the challenger and receives answers y1, y2. Each answer is E_k of x when b is 1 and pi of x when b is 0. At the end A outputs a guess b prime, and wins when b prime equals b.](figures/prp-game.svg)

*Figure 1. The PRP game. The adversary sees only the answers and must decide which box it is talking to.*

1. The challenger picks a random bit $b$, a random key $k$ and a uniformly random permutation $\pi \in \mathrm{Perm}(n)$.
2. The adversary $A$ sends queries $x_1, x_2, \dots$, each chosen after seeing earlier answers. It receives $E_k(x_i)$ if $b = 1$ and $\pi(x_i)$ if $b = 0$.
3. $A$ outputs a guess $b'$ and wins if $b' = b$.

> [!DEFINITION] PRP advantage
> $$
> \begin{aligned}
> \mathrm{Adv}^{\mathrm{PRP}}_E(A) = \bigl|\, &\Pr_{k}[A^{E_k} = 1] \\
> &- \Pr_{\pi}[A^{\pi} = 1] \,\bigr|.
> \end{aligned}
> $$
> $E$ is a **secure PRP** if this advantage is negligible for every probabilistic polynomial-time adversary. In concrete terms, $E$ is $(t, q, \varepsilon)$-secure if every adversary that runs in time at most $t$ and makes at most $q$ queries has advantage at most $\varepsilon$.

The concrete form is the one practitioners use. For AES-128 the best known attack, a biclique attack, recovers the key with about $2^{126.1}$ operations, so the best advantage known for time $t$ is roughly $\varepsilon \approx t/2^{126}$.

An example shows how the game catches a weak cipher. Take 8-bit blocks and $E_k(x) = x \oplus k$. The adversary asks for the images of 0 and 1 and says "cipher" if they differ only in the lowest bit. Under the XOR cipher they always do, since $(0 \oplus k) \oplus (1 \oplus k) = 1$. Under a random permutation, $\pi(1)$ is uniform over the 255 values other than $\pi(0)$, and exactly one of them is $\pi(0) \oplus 1$. The advantage is therefore $1 - 1/255 \approx 0.9961$ with only two queries.

```python title="prp_game.py"
# The PRP game against a weak 8-bit "cipher", E_k(x) = x XOR k.
import random

rng = random.Random(1)               # fixed seed, so every run prints the same
N, TRIALS = 256, 20000


def adversary(oracle):               # two queries; answer 1 ("cipher") if
    return int(oracle(0) ^ oracle(1) == 1)   # the outputs differ in bit 0 only


said_one = {"cipher": 0, "random": 0}
for _ in range(TRIALS):
    k = rng.randrange(N)
    said_one["cipher"] += adversary(lambda x: x ^ k)
    pi = list(range(N))
    rng.shuffle(pi)                  # a uniformly random permutation
    said_one["random"] += adversary(pi.__getitem__)

p1 = said_one["cipher"] / TRIALS
p0 = said_one["random"] / TRIALS
print(f"Pr[A says 1 | cipher] = {p1:.4f}")
print(f"Pr[A says 1 | random] = {p0:.4f}")
print(f"advantage             = {abs(p1 - p0):.4f}")
print(f"exact: 1 - 1/255      = {1 - 1 / 255:.4f}")
```

```text id="prp-game-out"
Pr[A says 1 | cipher] = 1.0000
Pr[A says 1 | random] = 0.0036
advantage             = 0.9964
exact: 1 - 1/255      = 0.9961
```

The estimate from 20,000 trials sits within sampling error of the exact value.

**Brute force sets a ceiling.** One attack works against every cipher: try keys until one maps a known plaintext to its ciphertext. It takes at most $2^\kappa$ trials, so a $\kappa$-bit key gives at most $\kappa$ bits of security. DES, with its 56-bit key, was searched in under a day in 1999. AES-128 needs about $2^{128}$ operations, far beyond any computer.

**Strong PRPs.** The plain game lets the adversary choose plaintexts, which models a chosen-plaintext attack. A **strong PRP** must stay indistinguishable when the adversary may also query the inverse: it gets the pair $(E_k, D_k)$ in one world and $(\pi, \pi^{-1})$ in the other. This models a chosen-ciphertext attacker, and real systems create such attackers. A server that decrypts what it receives and answers "padding ok" or "padding wrong", or takes measurably longer on one branch, is handing out answers to decryption queries. Padding-oracle attacks on CBC mode exploit exactly this, so the analysis of such a mode needs a strong PRP.

> [!DEEPER] Going deeper: the ideal cipher model
>
> Some proofs need more than any single key looks random. In the **ideal cipher model** every key $k$ names its own independent, uniformly random permutation $E_k$, and every party, adversary included, can query $E_k$ and $E_k^{-1}$ for any $k$ it likes. This is a stronger assumption than PRP security, because the adversary also controls the key, and no real cipher can provably meet it. It is a model, much like the random-oracle model for hashes. It is the standard setting for analysing constructions that build a cipher from a public permutation and key XORs, such as the Even-Mansour cipher, and for key-length extension schemes such as DESX, which appears [below](#round-keys).

<Quiz id="q3" />

## Switching between permutations and functions {#switching}

Many proofs go more smoothly when the object is a [pseudorandom function](/pseudorandomness) rather than a permutation, because a random function's outputs are independent of one another. A random permutation's outputs are almost independent; the only difference is that a permutation never repeats an output. The switching lemma measures what that difference costs.

> [!THEOREM] PRP/PRF switching lemma
> For any adversary making $q$ queries to an oracle on $n$-bit strings,
> $$
> \bigl|\Pr[A^{\pi} = 1] - \Pr[A^{f} = 1]\bigr| \le \frac{q^2}{2^{n+1}},
> $$
> where $\pi$ is a uniformly random permutation and $f$ a uniformly random function.

> [!PROOF]
> Run $A$ against a random function and look at the $q$ answers. As long as no two answers to distinct queries are equal, the answers have exactly the distribution a random permutation would give, since a random permutation answers fresh queries with distinct values chosen uniformly from those not yet used. So $A$ can behave differently only on the event that two answers collide. Each of the $\binom{q}{2}$ pairs collides with probability $2^{-n}$, and the union bound gives
> $$
> \Pr[\text{collision}] \le \frac{q(q-1)}{2} \cdot 2^{-n} \le \frac{q^2}{2^{n+1}}.
> $$

**A worked number.** Encrypt $2^{36}$ blocks under one AES-128 key. At 16 bytes per block that is $2^{40}$ bytes, one tebibyte. The bound is

$$
\frac{(2^{36})^2}{2^{129}} = \frac{2^{72}}{2^{129}} = 2^{-57},
$$

about one in $1.4 \times 10^{17}$. For a 128-bit block the bound stays negligible until $q$ approaches $2^{64}$, which is why proofs may treat AES as a pseudorandom function as long as the number of blocks per key stays far below $2^{64}$.

This is how the security proof of CTR mode goes. It first proves the mode secure when $E_k$ is replaced by a random function, where every keystream block is fresh and independent. Then it switches back to a random permutation and pays at most $q^2/2^{n+1}$ for doing so, and finally to the real cipher, paying its PRP advantage.

<Quiz id="q4" />

## Block size and the birthday bound {#birthday}

Brute force depends on the key length. A second limit depends only on the block length, and a longer key does nothing to move it.

A random permutation never repeats an output on distinct inputs, but the inputs to a block cipher in a mode such as CBC look random, and random $n$-bit values start repeating after about $2^{n/2}$ draws, the [birthday bound](/probability-for-cryptographers). Once two ciphertext blocks are equal, the mode leaks information about the plaintext. So one key should encrypt far fewer than $2^{n/2}$ blocks. The bound involves $n$ alone: AES-128 and AES-256 share the 128-bit block, and so the same limit.

| Cipher | Key (bits) | Block (bits) | Data at $2^{n/2}$ blocks | Status |
|---|---|---|---|---|
| DES | 56 | 64 | about 34 GB | broken |
| 3DES | 112 effective | 64 | about 34 GB | deprecated |
| AES-128 | 128 | 128 | about $2^{68}$ bytes | standard |
| AES-256 | 256 | 128 | about $2^{68}$ bytes | standard |

For a 64-bit block, $2^{32}$ blocks of 8 bytes is $2^{35}$ bytes, about 34 GB. For a 128-bit block, $2^{64}$ blocks of 16 bytes is $2^{68}$ bytes, about $2.95 \times 10^{8}$ terabytes.

**How long does that take?** At 100 Mbit/s a link carries $10^8/64 \approx 1.56 \times 10^6$ blocks of 64 bits per second, so it reaches $2^{32} \approx 4.29 \times 10^9$ blocks in about 2749 seconds, or 46 minutes. With 128-bit blocks it carries $7.8 \times 10^5$ blocks per second and needs about $2.36 \times 10^{13}$ seconds to reach $2^{64}$ blocks, roughly 750,000 years.

**Sweet32.** In 2016 Bhargavan and Leurent turned this arithmetic into an attack on 64-bit ciphers in real protocols. In CBC mode $C_i = E_k(P_i \oplus C_{i-1})$, and since $E_k$ is a permutation, two equal ciphertext blocks $C_i = C_j$ mean equal inputs:

$$
P_i \oplus P_j = C_{i-1} \oplus C_{j-1}.
$$

The right side is visible on the wire, so a collision hands the attacker the XOR of two plaintext blocks. They made a browser send the same secret HTTP cookie in a long 3DES-protected HTTPS session along with known traffic. After about $2^{32}$ blocks (32 GiB) collisions appeared, and each one that paired a cookie block with a known block revealed the cookie. The attack sped up the removal of 3DES from TLS, and it is the reason 64-bit block ciphers are considered obsolete for bulk encryption whatever their key length.

The program below runs the same leak in miniature. Its cipher is a uniformly random permutation of 16-bit blocks, the best any 16-bit cipher could be, and the first repeat still arrives after about $2^{8}$ blocks.

<details><summary>Full program: Sweet32 on a 16-bit block</summary>

```python title="sweet32.py"
# Sweet32 in miniature: CBC mode over an ideal 16-bit block cipher.
import math
import random

rng = random.Random(2016)            # fixed seed, so every run prints the same
N = 1 << 16
table = list(range(N))
rng.shuffle(table)                   # a random permutation: the best a 16-bit cipher can be


def first_repeat(blocks):
    chain = [rng.randrange(N)]       # chain[0] is the IV, chain[i + 1] is C_i
    where = {}
    for i, p in enumerate(blocks):
        c = table[p ^ chain[-1]]     # CBC: C_i = E(P_i xor C_(i-1))
        if c in where:
            return where[c], i, chain
        where[c] = i
        chain.append(c)
    return None


msg = [rng.randrange(N) for _ in range(4000)]
j, i, chain = first_repeat(msg)
print(f"repeat:  C_{j} = C_{i} = {chain[j + 1]:04X}")
print(f"P_{j} xor P_{i} = {msg[j] ^ msg[i]:04X}")
print(f"C_{j - 1} xor C_{i - 1} = {chain[j] ^ chain[i]:04X}")

firsts = [first_repeat([rng.randrange(N) for _ in range(4000)])[1] + 1 for _ in range(2000)]
print(f"average blocks to first repeat: {sum(firsts) / len(firsts):.0f}")
print(f"sqrt(pi/2 * 2^16)             : {math.sqrt(math.pi / 2 * N):.0f}")
```

```text id="sweet32-out"
repeat:  C_42 = C_71 = 8B10
P_42 xor P_71 = 6228
C_41 xor C_70 = 6228
average blocks to first repeat: 318
sqrt(pi/2 * 2^16)             : 321
```

</details>

Over 2000 messages the first repeat came after 318 blocks on average, close to the birthday estimate $\sqrt{\pi 2^{16}/2} \approx 321$.

<Quiz id="q5" />

## Confusion, diffusion and the SPN round {#confusion-diffusion}

We now know what a good block cipher must look like from outside. The rest of the chapter is about building one. In his 1949 paper "Communication Theory of Secrecy Systems", Shannon named the two properties a cipher needs.

> [!DEFINITION] Confusion and diffusion
> **Confusion** makes each ciphertext bit depend on the key bits in a complicated, nonlinear way. **Diffusion** makes each plaintext bit influence many ciphertext bits, so that local patterns in the plaintext are spread over the whole block.

Neither property is enough alone. Take confusion without diffusion: a keyed substitution applied to each byte separately, $c_i = S_k(m_i)$. Every byte position is still a classical monoalphabetic substitution. On English text the most frequent ciphertext byte is the image of the space character, and frequency analysis peels the rest off. Now take diffusion without confusion: an invertible linear map over bits, $c = Mm \oplus k$. Every ciphertext bit is a known linear combination of plaintext and key bits, so a handful of known plaintext-ciphertext pairs gives a system of linear equations that Gaussian elimination solves at once.

Shannon's answer was the **product cipher**: alternate a weak nonlinear step with a weak linear one and repeat. Each round on its own is easy to break, but the composition of many rounds is far stronger. A **substitution-permutation network** (SPN) is the most direct form of this idea. Each round does three things to the $n$-bit state:

1. XOR a **round key** into the state;
2. split the state into $n/m$ groups of $m$ bits and pass each through an $m$-bit **S-box** (confusion);
3. apply a **permutation or linear mixing layer** across the whole state (diffusion).

The last round usually skips the mixing layer, because mixing after the last S-boxes adds no strength: an attacker can undo a public linear map. AES is an SPN with a 128-bit block and 8-bit S-boxes, so each round runs $128/8 = 16$ S-boxes side by side.

## S-boxes {#sboxes}

The S-boxes are the only nonlinear part of an SPN, so the cipher's resistance to attack rests on them. An $m$-bit S-box is a map $S : \{0,1\}^m \to \{0,1\}^m$, usually a bijection, and small enough to store as a table. Designers look for four properties.

- **High nonlinearity.** No linear function of the input bits should agree with a linear function of the output bits much more or less often than half the time. This resists linear cryptanalysis.
- **Low differential uniformity.** No input difference should lead to one particular output difference unusually often. This resists differential cryptanalysis.
- **No fixed points**, so that $S(x) \ne x$ for every $x$.
- **High algebraic degree**, so that the output bits are not low-degree polynomials in the input bits, which resists algebraic attacks.

Our toy cipher uses this 4-bit S-box, written in hexadecimal. Its sixteen values are the first row of the first S-box of DES.

| $x$ | $S(x)$ | $x$ | $S(x)$ |
|---|---|---|---|
| 0 | E | 8 | 3 |
| 1 | 4 | 9 | A |
| 2 | D | A | 6 |
| 3 | 1 | B | C |
| 4 | 2 | C | 5 |
| 5 | F | D | 9 |
| 6 | B | E | 0 |
| 7 | 8 | F | 7 |

So $S(5) = $ F and $S(\mathrm{E}) = 0$. Every output appears once, so $S$ is a bijection, and no $x$ maps to itself.

**The difference distribution table.** Differential cryptanalysis follows pairs of inputs whose XOR difference is fixed. For an input difference $\Delta x$ and an output difference $\Delta y$, the DDT counts the inputs that carry one to the other:

$$
\begin{aligned}
&\mathrm{DDT}[\Delta x][\Delta y] \\
&\quad = \bigl|\{x : S(x) \oplus S(x \oplus \Delta x) = \Delta y\}\bigr|.
\end{aligned}
$$

The table has $2^m \times 2^m$ entries. Take $\Delta x = 3$. Of the 16 inputs, exactly 4 give output difference 9, so $\mathrm{DDT}[3][9] = 4$: a pair with input difference 3 leaves with output difference 9 with probability $4/16 = 1/4$.

![The difference distribution table of the toy S-box as a 16 by 16 grid, rows labelled by the input difference 0 to F and columns by the output difference 0 to F. Zero entries are left blank; the nonzero entries are 2, 4, 6 or 8, except the corner entry 16 for zero difference. The entry in row 3, column 9, which is 4, and the entry in row B, column 2, which is 8, are highlighted.](figures/ddt.svg)

*Figure 2. The DDT of the toy S-box. Every row sums to 16; the highlighted 8 in row B is the S-box's worst weakness.*

Each row sums to 16, since every input $x$ lands somewhere, and the entries are even, since $x$ and $x \oplus \Delta x$ always count together. The top row is special: difference 0 always gives difference 0. In the other 15 rows the average entry is 1, and an ideal S-box would keep every entry close to that. For a 4-bit bijection the best achievable maximum is 4. Our toy S-box falls short: $\mathrm{DDT}[\mathrm{B}][2] = 8$, so input difference B becomes output difference 2 for half of all inputs.

**The linear approximation table.** Linear cryptanalysis looks for a mask $\alpha$ on the input bits and a mask $\beta$ on the output bits whose parities agree unusually often. Writing $\alpha \cdot x$ for the parity of the bits of $x$ selected by $\alpha$, the bias is

$$
\varepsilon_{\alpha,\beta} = \frac{\bigl|\{x : \alpha \cdot x = \beta \cdot S(x)\}\bigr|}{2^m} - \frac{1}{2}.
$$

A good S-box keeps the largest $|\varepsilon_{\alpha,\beta}|$ over nonzero masks as small as possible. The program computes both tables for the toy S-box.

```python title="sbox.py"
# The toy 4-bit S-box: a bijection? How do differences and masks pass through it?
S = [0xE, 0x4, 0xD, 0x1, 0x2, 0xF, 0xB, 0x8, 0x3, 0xA, 0x6, 0xC, 0x5, 0x9, 0x0, 0x7]
print("bijection:", sorted(S) == list(range(16)))
print("fixed points:", [x for x in range(16) if S[x] == x])

ddt = [[0] * 16 for _ in range(16)]  # ddt[dx][dy] = #{x : S(x) ^ S(x ^ dx) = dy}
for dx in range(16):
    for x in range(16):
        ddt[dx][S[x] ^ S[x ^ dx]] += 1
print("row dx = 3:", ddt[3])
n, a, b = max((ddt[a][b], a, b) for a in range(1, 16) for b in range(16))
print(f"largest entry with dx != 0: DDT[{a:X}][{b:X}] = {n}")


def parity(v):                       # the dot product a.x is the parity of a & x
    return bin(v).count("1") % 2


def bias16(a, b):                    # 16 * bias = #{x : a.x = b.S(x)} - 8
    return sum(parity(a & x) == parity(b & S[x]) for x in range(16)) - 8


n, a, b = max((abs(bias16(a, b)), a, b) for a in range(16) for b in range(1, 16))
print(f"largest |bias|: {n}/16, for masks a = {a:X}, b = {b:X}")
```

```text id="sbox-out"
bijection: True
fixed points: []
row dx = 3: [0, 0, 2, 0, 2, 0, 0, 0, 0, 4, 2, 0, 2, 0, 0, 4]
largest entry with dx != 0: DDT[B][2] = 8
largest |bias|: 6/16, for masks a = 8, b = F
```

A bias of $6/16 = 3/8$ means the masked parities agree for 14 of the 16 inputs. Several mask pairs reach that value; the program reports the one with the largest input mask. A good 4-bit S-box keeps every bias at or below $1/4$.

**Where S-boxes come from.** Designers have used three approaches.

| Approach | How | Strength | Example |
|---|---|---|---|
| Algebraic | inversion in $GF(2^m)$ plus an affine map | provable bounds on nonlinearity and differences | AES |
| Heuristic search | search tables against several criteria at once | tunes many properties together | DES (with NSA input) |
| Pseudorandom | fill the table from public digits, such as those of $\pi$ | repeatable, nothing hidden | Blowfish |

The algebraic route gives the cleanest guarantees, and the [finite fields](/finite-fields) chapter supplies the arithmetic it needs.

<Quiz id="q6" />

## The mixing layer {#mixing}

S-boxes act on small groups of bits. Without a mixing layer an $n$-bit SPN would be $n/m$ separate small ciphers side by side, each attackable alone. The mixing layer connects them.

The simplest choice is a **bit permutation**: a fixed rewiring of the state. Its job is to scatter the four output bits of every S-box over different S-boxes of the following round. Our toy cipher has four S-boxes on a 16-bit state, with bits numbered 0 to 15 from the right, and moves bit $i$ to position

$$
P(i) = 4\,(i \bmod 4) + \lfloor i/4 \rfloor .
$$

Arrange the 16 bits as a 4-by-4 grid with one S-box per row; $P$ is the transpose. Bit $j$ of S-box $i$ becomes bit $i$ of S-box $j$, so each S-box sends one bit to every S-box of the next round. The transpose is its own inverse, which makes decryption easy.

Bigger ciphers mix with linear maps over a finite field. AES uses two steps. ShiftRows moves bytes between columns of its 4-by-4 byte state, and MixColumns multiplies each column by a fixed $4 \times 4$ matrix over $GF(2^8)$. Together they make every output byte depend on all 16 input bytes after two rounds.

![Three 4 by 4 grids of byte cells showing how a change spreads through AES. In the first grid one cell is shaded: one byte of the input differs. In the second, after one round, one full column of four cells is shaded, because MixColumns spreads a byte over its column. In the third, after two rounds, all sixteen cells are shaded, because ShiftRows moves the four changed bytes into four different columns before MixColumns spreads each of them.](figures/avalanche.svg)

*Figure 3. One changed byte of AES input reaches the whole state in two rounds.*

**Branch number.** How well does a linear layer $\theta$ spread differences? Count the nonzero words (bytes for AES, nibbles for the toy) of a nonzero input $x$ and of its output, and take the worst case:

$$
\mathcal{B}_d(\theta) = \min_{x \ne 0}\bigl(w(x) + w(\theta(x))\bigr),
$$

where $w$ counts nonzero words. A large branch number means that a difference in a few words is forced into many words after mixing. For a map on four words the largest possible value is $4 + 1 = 5$, since one nonzero input word can give at most four nonzero output words. AES MixColumns reaches 5. Matrices with this optimal property come from **maximum distance separable (MDS)** codes, and they reach full diffusion in the fewest rounds. The toy bit permutation has branch number only 2: a difference in one bit of one nibble becomes a difference in one bit of one nibble.

**Avalanche.** The practical test of diffusion is the avalanche effect: flipping one input bit should flip about half of the output bits, each with probability close to $1/2$. AES reaches this after about two rounds.

**Wide trails.** Daemen and Rijmen designed AES with the **wide trail strategy**. Instead of analysing every possible path of differences, they lower-bound the number of **active S-boxes** (those whose input difference is nonzero) in any trail, using the branch number. In AES any trail over four rounds has at least $5^2 = 25$ active S-boxes. Each active AES S-box passes a given difference with probability at most $2^{-6}$, so every four-round differential trail has probability at most

$$
(2^{-6})^{25} = 2^{-150},
$$

far below the $2^{-128}$ an attacker would need to beat with a 128-bit block.

<Quiz id="q7" />

## Round keys, slide attacks and whitening {#round-keys}

The key enters an SPN only through the round keys XORed into the state. A **key schedule** derives these round keys from the master key. Why not simply use the master key in every round?

**The slide attack.** If every round applies the same keyed function $F_k$, the cipher is $E_k = F_k \circ F_k \circ \dots \circ F_k$, and it is self-similar. Suppose two known pairs $(P_1, C_1)$ and $(P_2, C_2)$ satisfy $P_2 = F_k(P_1)$. Then

$$
C_2 = F_k(F_k^{r}(P_1)) = F_k^{r}(F_k(P_1)) = F_k(C_1),
$$

since applying one more round before or after the other $r$ rounds gives the same result. Such a slid pair reduces the whole cipher to one round, and one round is easy to break: in our toy, $F_k(x) = P(S(x \oplus k))$, so $P_2 = F_k(P_1)$ gives $k$ directly. Among $N$ known pairs there are about $N^2$ ordered pairs, each slid with probability $2^{-n}$, so about $2^{n/2}$ known plaintexts contain a slid pair. That count does not depend on the number of rounds, so adding rounds does not help.

<details><summary>Full program: a slide attack on a toy SPN with one repeated round key</summary>

```python title="slide.py"
# A slide attack on a toy SPN whose rounds all use the same 16-bit key.
import random

S = [0xE, 0x4, 0xD, 0x1, 0x2, 0xF, 0xB, 0x8, 0x3, 0xA, 0x6, 0xC, 0x5, 0x9, 0x0, 0x7]
SI = [S.index(y) for y in range(16)]


def sub(x, box):
    return sum(box[x >> 4 * j & 0xF] << 4 * j for j in range(4))


def perm(x):
    return sum((x >> i & 1) << 4 * (i % 4) + i // 4 for i in range(16))


SP = [perm(sub(x, S)) for x in range(1 << 16)]       # S-boxes then perm, as a table
UNDO = [sub(perm(y), SI) for y in range(1 << 16)]    # its inverse


def F(x, k):                     # one round: XOR the key, S-boxes, perm
    return SP[x ^ k]


def E(x, k, rounds):
    for _ in range(rounds):
        x = F(x, k)
    return x


rng = random.Random(1999)        # fixed seed, so every run prints the same
KEY = 0x3A94                     # secret: the attacker sees only (p, c) pairs
for rounds in (4, 16, 64):
    known = [(p, E(p, KEY, rounds)) for p in rng.sample(range(1 << 16), 600)]
    guesses = set()
    for p1, c1 in known:
        for p2, c2 in known:
            k = UNDO[p2] ^ p1    # the only key with F(p1) = p2 ...
            if F(c1, k) == c2:   # ... and a slid pair also has F(c1) = c2
                guesses.add(k)
    keys = [k for k in guesses if all(E(p, k, rounds) == c for p, c in known[:3])]
    print(f"{rounds:2d} rounds: {len(guesses)} candidate keys, survivors",
          [f"{k:04X}" for k in keys])
```

```text id="slide-out"
 4 rounds: 10 candidate keys, survivors ['3A94']
16 rounds: 4 candidate keys, survivors ['3A94']
64 rounds: 7 candidate keys, survivors ['3A94']
```

</details>

With 600 known pairs, a little more than $2^8 = 256$, the program recovers the key of the 16-bit toy whether it has 4, 16 or 64 rounds. Distinct round keys break the self-similarity, and real key schedules also add round constants so that no two rounds compute the same function.

A good key schedule spreads every master-key bit over many round-key bits, resists **related-key attacks** (where the attacker sees encryptions under keys with a known relation), and is cheap to run, which matters when keys change often, as TLS session keys do.

**Key whitening.** If the first operation of a cipher were an S-box layer, its input would be the known plaintext, and the attacker could compute the first layer's output for free. The same holds at the end, where the last layer's output is the known ciphertext. **Key whitening** adds one key XOR at the very start of the cipher and another at the very end, so that both outer layers see only key-dependent values. Rivest introduced it in 1984 in DESX, which XORs extra key material around DES. The name comes from signal processing, where whitening a signal makes it look like white noise.

**Decryption.** An SPN is decrypted by undoing each step in reverse order: XOR the round keys in reverse, apply the inverse permutation, and apply the inverse S-box. This is the second reason S-boxes must be bijections; a non-invertible S-box makes the cipher undecryptable. A Feistel network, the subject of the [next chapter](/feistel-networks-and-des), decrypts with the same round function it encrypts with. AES therefore needs both the S-box and its inverse, as two tables or one table plus on-the-fly inversion, which roughly doubles the S-box hardware; the hardware-security chapter [AES inside out](/aes-inside-out) shows the circuits.

<Quiz id="q8" />

## A toy SPN by hand {#toy-spn}

Here is a complete SPN small enough to run on paper.

- **Block:** 16 bits, as four 4-bit nibbles.
- **Key:** 32 bits, split into round keys $k_1$ and $k_2$, with a third key $k_3 = k_1 \oplus k_2$.
- **Round 1:** XOR $k_1$, apply the S-box to each nibble, apply the bit permutation $P$.
- **Round 2:** XOR $k_2$, apply the S-box to each nibble, then XOR $k_3$ as output whitening. There is no permutation in the last round.

![The toy SPN as a pipeline. A 16-bit plaintext m at the top is XORed with k1 and enters four 4-bit S-boxes side by side. Sixteen wires from the S-box outputs cross to the inputs of the next row according to the bit permutation, which sends one bit from every S-box to every S-box. The state is XORed with k2, passes through a second row of four S-boxes, and is XORed with k3 to give the ciphertext c. A brace on the right marks round 1 and round 2.](figures/toy-spn.svg)

*Figure 4. The two-round toy SPN. The wires between the rows are the transpose permutation.*

Encrypt the plaintext 0x26B7 with $k_1 = $ 0x3A94 and $k_2 = $ 0xF1D6, so that $k_3 = $ 0xCB42 in hexadecimal. The table follows the state through each step.

| Step | Operation | State |
|---|---|---|
| start | plaintext $m$ | 0x26B7 |
| 1 | XOR $k_1$ | 0x1C23 |
| 2 | S-boxes: nibbles 1, C, 2, 3 become 4, 5, D, 1 | 0x45D1 |
| 3 | bit permutation $P$ | 0x2E07 |
| 4 | XOR $k_2$ | 0xDFD1 |
| 5 | S-boxes: nibbles D, F, D, 1 become 9, 7, 9, 4 | 0x9794 |
| 6 | XOR $k_3$ (whitening) | 0x5CD6 |

Step 3 is the only one that needs care. Write 0x45D1 as four rows of bits, `0100`, `0101`, `1101` and `0001`, most significant nibble first. Reading the columns from left to right gives `0010`, `1110`, `0000` and `0111`, so the permuted state is 0x2E07 in hexadecimal. The ciphertext is 0x5CD6 in hexadecimal.

The program does the same steps, prints every intermediate state, decrypts, and checks that every one of the 65,536 possible blocks decrypts correctly under this key.

```python title="toyspn.py"
# A toy 16-bit SPN: two rounds, four 4-bit S-boxes, a bit permutation.
S = [0xE, 0x4, 0xD, 0x1, 0x2, 0xF, 0xB, 0x8, 0x3, 0xA, 0x6, 0xC, 0x5, 0x9, 0x0, 0x7]
SI = [S.index(y) for y in range(16)]          # the inverse S-box


def sub(x, box):                 # the S-box on each of the four nibbles
    return sum(box[x >> 4 * j & 0xF] << 4 * j for j in range(4))


def perm(x):                     # bit i moves to 4*(i % 4) + i // 4
    return sum((x >> i & 1) << 4 * (i % 4) + i // 4 for i in range(16))


def encrypt(m, k1, k2, show=False):
    s = [m ^ k1]                                 # round 1: key, S-boxes, perm
    s += [sub(s[-1], S)];  s += [perm(s[-1])]
    s += [s[-1] ^ k2];  s += [sub(s[-1], S)]     # round 2: key, S-boxes
    s += [s[-1] ^ k1 ^ k2]                       # whitening with k3 = k1 ^ k2
    if show:
        print("states:", " ".join(f"{v:04X}" for v in s))
    return s[-1]


def decrypt(c, k1, k2):          # every step undone in reverse order;
    x = sub(c ^ k1 ^ k2, SI) ^ k2                # perm is its own inverse
    return sub(perm(x), SI) ^ k1


c = encrypt(0x26B7, 0x3A94, 0xF1D6, show=True)
print(f"ciphertext {c:04X}, decrypts to {decrypt(c, 0x3A94, 0xF1D6):04X}")
ok = all(decrypt(encrypt(m, 0x3A94, 0xF1D6), 0x3A94, 0xF1D6) == m for m in range(1 << 16))
print("all 65536 blocks decrypt correctly:", ok)
```

```text id="toyspn-out"
states: 1C23 45D1 2E07 DFD1 9794 5CD6
ciphertext 5CD6, decrypts to 26B7
all 65536 blocks decrypt correctly: True
```

The six states match the hand computation, and decryption returns the plaintext.

## From the toy to a real cipher {#toy-to-real}

A real SPN has the same skeleton as the toy, scaled up: 8-bit S-boxes on a 128-bit block, a linear mixing layer with a high branch number in place of a bit permutation, between 10 and 14 rounds, and a real key schedule. The scaling matters most in the count of active S-boxes.

In the toy, a single active S-box can feed a single active S-box in the next round, so a two-round trail can have as few as two active S-boxes. One such trail starts with input difference 0x0B00 in hexadecimal. The third nibble's S-box turns B into 2 with probability $8/16$, the permutation carries that single bit to nibble 1 as difference 4, and the S-box there turns 4 into 6 with probability $6/16$. The output difference 0x0060 follows from input difference 0x0B00 with probability at least

$$
\frac{8}{16} \cdot \frac{6}{16} = \frac{3}{16},
$$

where a random permutation would give about $2^{-16}$. In AES the branch number forces at least 25 active S-boxes into every four-round trail, and that guarantee is what the extra size and the MDS mixing buy.

Lightweight ciphers for RFID tags and small sensors, such as PRESENT, GIFT and SKINNY, move part of the way back toward the toy: smaller S-boxes (PRESENT uses a single 4-bit one), slimmer key schedules, and more rounds to make up for the weaker rounds. SIMON and SPECK go further and drop S-boxes for AND, rotation and addition.

**A last exercise.** Encrypt the all-zero block 0x0000 with the same keys, $k_1 = $ 0x3A94 and $k_2 = $ 0xF1D6, by hand.

> [!SOLUTION] Show solution
>
> 1. XOR $k_1$: 0x0000 $\oplus$ 0x3A94 gives 0x3A94
> 2. S-boxes: the nibbles 3, A, 9, 4 become 1, 6, A, 2, giving 0x16A2
> 3. Permutation: the rows `0001`, `0110`, `1010`, `0010` read by columns give `0010`, `0100`, `0111`, `1000`, which is 0x2478
> 4. XOR $k_2$: 0x2478 $\oplus$ 0xF1D6 gives 0xD5AE
> 5. S-boxes: the nibbles D, 5, A, E become 9, F, 6, 0, giving 0x9F60
> 6. XOR $k_3$: 0x9F60 $\oplus$ 0xCB42 gives the ciphertext 0x5422

The next chapter, on [Feistel networks and DES](/feistel-networks-and-des), builds a block cipher by a different route, one in which the round function need not be invertible at all.

## Sources {#sources}

- Shannon, "Communication Theory of Secrecy Systems", *Bell System Technical Journal*, 1949.
- Luby and Rackoff, "How to Construct Pseudorandom Permutations from Pseudorandom Functions", *SIAM Journal on Computing*, 1988.
- Bellare and Rogaway, "Code-Based Game-Playing Proofs and the Security of Triple Encryption", EUROCRYPT 2006.
- Bhargavan and Leurent, "On the Practical (In-)Security of 64-bit Block Ciphers", ACM CCS 2016.
- NIST FIPS 197, "Advanced Encryption Standard (AES)", 2001, updated 2023.
- NIST FIPS 46-3, "Data Encryption Standard (DES)", 1999.
- NIST SP 800-38A, "Recommendation for Block Cipher Modes of Operation", 2001.
- Daemen and Rijmen, *The Design of Rijndael*, Springer, 2002.
- Bogdanov, Khovratovich and Rechberger, "Biclique Cryptanalysis of the Full AES", ASIACRYPT 2011.
- Leander and Poschmann, "On the Classification of 4 Bit S-boxes", WAIFI 2007.
- Biryukov and Wagner, "Slide Attacks", FSE 1999.
- Kilian and Rogaway, "How to Protect DES Against Exhaustive Key Search", *Journal of Cryptology*, 2001.
- Even and Mansour, "A Construction of a Cipher from a Single Pseudorandom Permutation", *Journal of Cryptology*, 1997.
- Coppersmith, "The Data Encryption Standard (DES) and its Strength against Attacks", *IBM Journal of Research and Development*, 1994.
- Schneier, "Description of a New Variable-Length Key, 64-bit Block Cipher (Blowfish)", FSE 1993.
- Bogdanov and colleagues, "PRESENT: An Ultra-Lightweight Block Cipher", CHES 2007.
