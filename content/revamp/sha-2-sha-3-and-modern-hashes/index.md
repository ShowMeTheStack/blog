---
title: "SHA-2, SHA-3 and Modern Hash Functions"
slug: "sha-2-sha-3-and-modern-hashes"
date: "2026-12-24"
updated: "2026-12-24"
description: "How MD5 and SHA-1 were broken, how SHA-256 compresses a block, how the SHA-3 sponge and Keccak work, what SHAKE, KMAC and TupleHash add, where BLAKE2 and BLAKE3 fit, and how to choose a hash that can be replaced later."
tags: [cryptography, hash-functions, md5, sha-1, sha-256, sha-3, sponge, keccak, shake, kmac, blake2, blake3]
series: "cryptography"
series_order: 26
teaches: [md5-sha1-breaks, chosen-prefix-collision, sha-2-family, sha-256-compression, nothing-up-my-sleeve-constants, sha-3-competition, sponge-construction, keccak-f-1600, shake-xof, cshake-kmac-tuplehash, blake2, blake3, hash-choice, hash-agility]
mentions: [merkle-damgard, birthday-attack, length-extension, davies-meyer, hmac, chacha20, argon2, grover-search]
prerequisites: [hash-functions-and-merkle-damgard, aes-rijndael]
merged_from: []
---

The [previous chapter](/hash-functions-and-merkle-damgard) built a hash function from a compression function with the Merkle-Damgård chain and worked out, from the birthday bound, how long a digest must be. This chapter turns to the hash functions that systems actually use. It begins with MD5 and SHA-1, whose breaks shaped what followed: SHA-2, today's workhorse; SHA-3, a sponge; the extendable-output functions SHAKE and KMAC; and the fast designs BLAKE2 and BLAKE3. It ends with how to choose among them and how to keep that choice changeable.

The Python programs are small models written for learning, each checked against Python's `hashlib` and published test vectors; real systems should use a vetted cryptographic library.

## How MD5 and SHA-1 fell {#md5-sha1}

NIST publishes the standard hash functions as Federal Information Processing Standards (FIPS) under the name SHA, the Secure Hash Algorithm. The story starts with a hash from outside NIST.

**MD5.** Ron Rivest designed MD5 in 1991 and published it as RFC 1321 in 1992. It is a Merkle-Damgård hash with a 128-bit digest and 512-bit blocks, and its compression function runs 4 rounds of 16 operations. In the 1990s it protected TLS certificates, file integrity and stored passwords. The birthday bound puts a generic collision at $2^{64}$ evaluations.

The attacks came in stages. In 1993 den Boer and Bosselaers found pseudo-collisions: one message block giving the same output from two different chaining values. In 1996 Dobbertin found collisions of the compression function from a chaining value of his choice. In 2004 Xiaoyun Wang and her co-authors announced full MD5 collisions, and the 2005 paper by Wang and Yu found one with about $2^{39}$ MD5 evaluations, $2^{25}$ times less work than the birthday bound; later refinements brought an MD5 collision down to seconds on a laptop.

**Identical and chosen prefixes.** Wang's attack gives an **identical-prefix** collision: both messages start with the same prefix $P$, and the attacker finds blocks $M \ne M'$ with $H(P \,\|\, M) = H(P \,\|\, M')$. In a **chosen-prefix** collision the attacker picks two different prefixes $P$ and $P'$, say two TLS certificates with different names, and still finds $H(P \,\|\, M) = H(P' \,\|\, M')$. Either way the Merkle-Damgård chain keeps the collision alive: once the chaining values agree, any common ending $S$ gives

$$
H(P \,\|\, M \,\|\, S) = H(P' \,\|\, M' \,\|\, S).
$$

Stevens, Lenstra and de Weger made chosen-prefix MD5 collisions practical in 2007, and in 2008 Stevens, Sotirov and colleagues used one to create a rogue certificate authority. They built a website certificate and a certificate authority certificate with the same MD5 digest, had a real CA sign the first, and copied the signature onto the second, which verified because a signature covers only the digest. MD5 was then dropped from TLS certificates. In 2012 the Flame espionage malware, attributed to a state actor, used an MD5 chosen-prefix collision against Microsoft's Terminal Services licensing service to obtain a code-signing certificate and spread through Windows Update. Stevens later showed, from the forged certificate alone, that the attackers had used a previously unknown variant of the attack.

**SHA-1.** NIST published SHA-1 in 1995. Its 160-bit digest puts the birthday bound at $2^{80}$. In 2005 Wang, Yin and Yu described a collision attack costing about $2^{69}$, far below the bound but too expensive to run. The practical break, SHAttered, came from Google and CWI Amsterdam in 2017: two PDF files, one showing a blue page and one a red page, with the same SHA-1 digest. They share a header, differ in a pair of near-collision blocks found with Wang-style differential paths, and then continue identically. The search took about $2^{63.1}$ SHA-1 computations, roughly $9.2 \times 10^{18}$, run as 6,500 CPU-years and 110 GPU-years in Google's cloud. In 2020 Leurent and Peyrin found a chosen-prefix SHA-1 collision at about $2^{63.4}$, for under 50,000 US dollars of rented GPUs, and showed that a signature vouching for one PGP key could be made to vouch for another key with a different owner. NIST, the CA/Browser Forum and the browsers have all deprecated SHA-1.

| Year | Event | Work |
|---|---|---|
| 1993 | MD5 pseudo-collisions | |
| 1996 | MD5 compression-function collisions | |
| 2004 | Full MD5 collision | $2^{39}$ |
| 2005 | SHA-1 collision attack on paper | $2^{69}$ |
| 2007 | Practical MD5 chosen-prefix collisions | |
| 2008 | Rogue certificate authority from MD5 | |
| 2012 | Flame forges a Microsoft code signature | |
| 2017 | SHAttered, the first SHA-1 collision | $2^{63.1}$ |
| 2020 | SHA-1 chosen-prefix collision | $2^{63.4}$ |

Three lessons follow. Cryptanalysis improves steadily: for both functions roughly a decade separated the first serious academic weakness from a practical break, so waiting for the practical break before migrating is a mistake. Migration is slow: MD5-signed digital certificates were still trusted in 2012, and SHA-1 TLS certificates were issued until 2016. Systems therefore need cryptographic agility, the ability to replace a hash without a redesign, which the [last section](#choosing) returns to. MD5 and SHA-1 remain acceptable only where no attacker is involved, as a checksum against accidental corruption or a cache key.

<Quiz id="q1" />

## The SHA-2 family {#sha2-family}

NIST published SHA-2 in 2001 and standardised it in FIPS 180-2; the current text is FIPS 180-4. The family has two Merkle-Damgård compression functions, one on 32-bit words and one on 64-bit words, and several output sizes. All sizes in the table are in bits; collision security is half the digest length, from the birthday bound.

| Variant | Digest | Block | Word | Rounds | Collision security |
|---|---|---|---|---|---|
| SHA-224 | 224 | 512 | 32 | 64 | 112 |
| SHA-256 | 256 | 512 | 32 | 64 | 128 |
| SHA-384 | 384 | 1024 | 64 | 80 | 192 |
| SHA-512 | 512 | 1024 | 64 | 80 | 256 |
| SHA-512/256 | 256 | 1024 | 64 | 80 | 128 |

SHA-224 is SHA-256 with a different initial value and the output cut to 224 bits, and SHA-384 is SHA-512 treated the same way. FIPS 180-4 also defines SHA-512/t, the SHA-512 compression function from a new initial value for each output length $t$; the approved versions are SHA-512/224 and SHA-512/256. Because the initial values differ, a SHA-224 digest is not the start of the SHA-256 digest of the same message, and each variant behaves as an unrelated function.

SHA-256, the most widely deployed member, secures TLS, code signing, SSH and Bitcoin. SHA-512 has the same structure with wider words, a larger block and more rounds.

## Inside the SHA-256 compression function {#sha256-compression}

The compression function takes a 256-bit chaining value and a 512-bit block and returns the next chaining value. It works on eight 32-bit words $a, b, \dots, h$, and all additions are modulo $2^{32}$.

**Constants with nothing up the sleeve.** The initial value comes from square roots: for each of the eight smallest primes, keep 32 bits of the fractional part of its square root. For $\sqrt{2} = 1.41421356\ldots$ the fraction times $2^{32}$ is 1779033703.95, whose integer part in hexadecimal is `6a09e667`, word $a$ of the initial value. The 64 round constants $K_0, \dots, K_{63}$ are made the same way from cube roots, using every prime from 2 up to 311. Anyone can recompute these **nothing-up-my-sleeve numbers**, so the designers had no freedom to plant constants with a hidden weakness.

**The message schedule.** The block supplies 16 words $W_0, \dots, W_{15}$, and the remaining 48 words are derived from earlier ones, so every message bit reaches many rounds:

$$
\begin{aligned}
W_i &= \sigma_1(W_{i-2}) + W_{i-7}\\
&\quad + \sigma_0(W_{i-15}) + W_{i-16},\\
\sigma_0(x) &= R^{7}(x) \oplus R^{18}(x) \oplus S^{3}(x),\\
\sigma_1(x) &= R^{17}(x) \oplus R^{19}(x) \oplus S^{10}(x),
\end{aligned}
$$

for $i$ from 16 to 63. Here $R^n$ rotates a word $n$ places to the right and $S^n$ shifts it right, dropping bits.

**One round.** Round $i$ computes two temporary words,

$$
\begin{aligned}
T_1 &= h + \Sigma_1(e) + \mathrm{Ch}(e,f,g) + K_i + W_i,\\
T_2 &= \Sigma_0(a) + \mathrm{Maj}(a,b,c),
\end{aligned}
$$

from four helper functions:

$$
\begin{aligned}
\Sigma_0(a) &= R^{2}(a) \oplus R^{13}(a) \oplus R^{22}(a),\\
\Sigma_1(e) &= R^{6}(e) \oplus R^{11}(e) \oplus R^{25}(e),\\
\mathrm{Ch}(e,f,g) &= (e \wedge f) \oplus (\neg e \wedge g),\\
\mathrm{Maj}(a,b,c) &= (a \wedge b) \oplus (a \wedge c) \oplus (b \wedge c).
\end{aligned}
$$

$\mathrm{Ch}$ lets each bit of $e$ choose the bit of $f$ (where $e$ is 1) or of $g$ (where $e$ is 0). With 4-bit words $e$ = `1100`, $f$ = `1010` and $g$ = `0110`, it takes the first two bits of $f$ and the last two of $g$ and gives `1010`. $\mathrm{Maj}$ outputs, in each position, the bit that at least two of its inputs share; on the same three words it gives `1110`. Then the words move down one place and two new values enter:

$$
a \leftarrow T_1 + T_2, \qquad e \leftarrow d + T_1,
$$

while $b, c, d$ take the old $a, b, c$ and $f, g, h$ take the old $e, f, g$. Only two words are freshly computed in each round.

![Eight boxes in a row labelled a to h for the words entering a round. Arrows from a, b and c go to a box T2 computing Sigma0 of a plus Maj of a, b and c. Arrows from e, f, g and h, together with the round constant K_i and schedule word W_i, go to a box T1 computing h plus Sigma1 of e plus Ch of e, f and g plus K_i plus W_i. Below, a second row of eight boxes shows the words after the round: a receives T1 plus T2, e receives d plus T1, and diagonal arrows show b, c, d taking the old a, b, c and f, g, h taking the old e, f, g.](figures/sha256-round.svg)

*Figure 1. One round of SHA-256: two new words, six shifted copies.*

**Feed-forward.** After 64 rounds the eight words are added, word by word and modulo $2^{32}$, to the chaining value that entered. This is the Davies-Meyer construction: the rounds act as a block cipher keyed by the message block, and the cipher's input is added to its output. The rounds alone can be run backwards by anyone who knows the block, which would turn a target output into a matching input; the addition stops that, because undoing it requires the very input being sought.

The model below follows the standard. The full program computes the constants from the primes, checks the two examples printed in the standard and `hashlib`, and cuts the rounds short to watch one flipped message bit spread.

```python id="sha256-core"
def compress(state, block, rounds=64):
    w = [int.from_bytes(block[4 * i:4 * i + 4], "big") for i in range(16)]
    for i in range(16, 64):                    # the 48 derived schedule words
        s0 = rotr(w[i - 15], 7) ^ rotr(w[i - 15], 18) ^ (w[i - 15] >> 3)
        s1 = rotr(w[i - 2], 17) ^ rotr(w[i - 2], 19) ^ (w[i - 2] >> 10)
        w.append((s1 + w[i - 7] + s0 + w[i - 16]) & MASK)
    a, b, c, d, e, f, g, h = state
    for i in range(rounds):
        t1 = (h + big_sigma1(e) + ch(e, f, g) + K[i] + w[i]) & MASK
        t2 = (big_sigma0(a) + maj(a, b, c)) & MASK
        h, g, f, e = g, f, e, (d + t1) & MASK
        d, c, b, a = c, b, a, (t1 + t2) & MASK
    # feed-forward (Davies-Meyer): add the chaining value that came in
    return [(x + y) & MASK for x, y in zip(state, (a, b, c, d, e, f, g, h))]
```

```text output-of="sha256_toy"
IV a..h : 6a09e667 bb67ae85 3c6ef372 a54ff53a 510e527f 9b05688c 1f83d9ab 5be0cd19
K[0] = 428a2f98, K[63] = c67178f2
SHA-256('abc') = ba7816bf8f01cfea414140de5dae2223
                 b00361a396177a9cb410ff61f20015ad
FIPS example 'abc' matches: True
FIPS two-block example matches: True
agrees with hashlib on 150 inputs: True
 1 rounds:   3 of 256 output bits change
 2 rounds:  18 of 256 output bits change
 4 rounds:  88 of 256 output bits change
 8 rounds: 139 of 256 output bits change
16 rounds: 140 of 256 output bits change
64 rounds: 134 of 256 output bits change
```

<details><summary>Full program: SHA-256 with computed constants</summary>

```python title="sha256_toy.py"
# SHA-256 written from the Secure Hash Standard (FIPS 180-4) for learning.
# Real systems call a vetted library; this model is checked against hashlib
# and against the standard's own examples.
import hashlib
from math import isqrt

MASK = 0xFFFFFFFF
PRIMES = [n for n in range(2, 320) if all(n % d for d in range(2, isqrt(n) + 1))][:64]


def icbrt(n):                                  # floor of the cube root of n
    lo, hi = 0, 1 << (n.bit_length() // 3 + 1)
    while lo < hi:
        mid = (lo + hi + 1) // 2
        lo, hi = (mid, hi) if mid ** 3 <= n else (lo, mid - 1)
    return lo


# Nothing up the sleeve: 32 fractional bits of square roots and cube roots of primes.
IV = [isqrt(p << 64) & MASK for p in PRIMES[:8]]
K = [icbrt(p << 96) & MASK for p in PRIMES]


def rotr(x, n):
    return ((x >> n) | (x << (32 - n))) & MASK


def big_sigma0(a):
    return rotr(a, 2) ^ rotr(a, 13) ^ rotr(a, 22)


def big_sigma1(e):
    return rotr(e, 6) ^ rotr(e, 11) ^ rotr(e, 25)


def ch(e, f, g):                               # e chooses between f and g, bit by bit
    return (e & f) ^ (~e & g)


def maj(a, b, c):                              # bitwise majority vote
    return (a & b) ^ (a & c) ^ (b & c)


def compress(state, block, rounds=64):
    w = [int.from_bytes(block[4 * i:4 * i + 4], "big") for i in range(16)]
    for i in range(16, 64):                    # the 48 derived schedule words
        s0 = rotr(w[i - 15], 7) ^ rotr(w[i - 15], 18) ^ (w[i - 15] >> 3)
        s1 = rotr(w[i - 2], 17) ^ rotr(w[i - 2], 19) ^ (w[i - 2] >> 10)
        w.append((s1 + w[i - 7] + s0 + w[i - 16]) & MASK)
    a, b, c, d, e, f, g, h = state
    for i in range(rounds):
        t1 = (h + big_sigma1(e) + ch(e, f, g) + K[i] + w[i]) & MASK
        t2 = (big_sigma0(a) + maj(a, b, c)) & MASK
        h, g, f, e = g, f, e, (d + t1) & MASK
        d, c, b, a = c, b, a, (t1 + t2) & MASK
    # feed-forward (Davies-Meyer): add the chaining value that came in
    return [(x + y) & MASK for x, y in zip(state, (a, b, c, d, e, f, g, h))]


def sha256(msg):
    n = len(msg)
    padded = msg + b"\x80" + b"\x00" * ((55 - n) % 64) + (8 * n).to_bytes(8, "big")
    state = IV
    for i in range(0, len(padded), 64):
        state = compress(state, padded[i:i + 64])
    return b"".join(x.to_bytes(4, "big") for x in state)


if __name__ == "__main__":
    print("IV a..h :", " ".join(f"{x:08x}" for x in IV))
    print(f"K[0] = {K[0]:08x}, K[63] = {K[63]:08x}")
    abc = sha256(b"abc").hex()
    print("SHA-256('abc') =", abc[:32])
    print("                 " + abc[32:])
    print("FIPS example 'abc' matches:",
          abc == "ba7816bf8f01cfea414140de5dae2223b00361a396177a9cb410ff61f20015ad")
    two = b"abcdbcdecdefdefgefghfghighijhijkijkljklmklmnlmnomnopnopq"
    print("FIPS two-block example matches:",
          sha256(two).hex() == "248d6a61d20638b8e5c026930c3e6039a33ce45964ff2167f6ecedd419db06c1")
    tests = [bytes((7 * i + j) % 256 for j in range(i)) for i in range(150)]
    print("agrees with hashlib on", len(tests), "inputs:",
          all(sha256(m) == hashlib.sha256(m).digest() for m in tests))
    # Diffusion: flip one bit of the first message word and cut the rounds short.
    block = bytes(64)
    flipped = b"\x01" + bytes(63)
    for r in (1, 2, 4, 8, 16, 64):
        x, y = compress(IV, block, r), compress(IV, flipped, r)
        diff = sum(bin(u ^ v).count("1") for u, v in zip(x, y))
        print(f"{r:2d} rounds: {diff:3d} of 256 output bits change")
```

</details>

The last lines compare the all-zero block with the same block with one bit flipped. After 1 round only 3 output bits differ, after 4 rounds 88 do, and from 8 rounds on about half of the 256 bits differ, as for a random function. The remaining rounds are the security margin, left for attacks that work on shortened versions to fight through.

<Quiz id="q2" />

## How safe and how fast SHA-2 is {#sha2-status}

No known attack threatens full SHA-256. Cryptanalysts measure how safe it is by attacking versions with fewer rounds, and the untouched rounds are the margin:

| Attack on SHA-256 | Rounds reached | Margin |
|---|---|---|
| Collision (Mendel, Nad and Schläffer, 2013) | 31 of 64 | 33 |
| Preimage (Khovratovich, Rechberger and Savelieva, 2012) | 45 of 64 | 19 |

Measured in rounds, both margins are larger than that of AES.

**Speed.** In software SHA-256 runs at about 200 to 500 MB/s per core on x86-64. Processors with the Intel SHA extensions (SHA-NI) or the ARMv8 SHA-2 instructions raise that above 2 GB/s. SHA-512 does 80 rounds on 128-byte blocks, so on a 64-bit processor without these instructions it handles more bytes per round and beats SHA-256; on a 32-bit processor its 64-bit additions are emulated and it is slower. Typical figures:

| Hash | Collision security | Software | With SHA-NI |
|---|---|---|---|
| SHA-256 | 128 bits | about 300 MB/s | about 2 GB/s |
| SHA-384 | 192 bits | about 450 MB/s | about 450 MB/s |
| SHA-512 | 256 bits | about 450 MB/s | about 450 MB/s |
| SHA-512/256 | 128 bits | about 450 MB/s | about 450 MB/s |

On x86 the SHA extensions speed up only SHA-256 and SHA-1, so the belief that SHA-512 is always faster on a 64-bit server fails exactly where SHA-NI is present, and a benchmark should say whether such instructions were used.

**SHA-512/256.** Added to FIPS 180-4 in 2012, SHA-512/256 gives SHA-256's collision security at about 1.5 times its software speed on x86-64 without SHA-NI. It outputs only 256 of its 512 state bits, so nobody can rebuild the state to continue the chain, and it resists the length extension that plain SHA-256 suffers. With SHA-NI, SHA-256 is faster again.

Use SHA-256 by default, SHA-512 for 256-bit collision resistance or 64-bit software speed, and SHA-224 and SHA-384 only for compatibility.

<Quiz id="q3" />

## The SHA-3 competition {#sha3-competition}

After the 2005 attacks on SHA-1, NIST worried that SHA-2, which shares its design ideas, could fall the same way. In 2007 it opened a public competition for an alternative with a different design that could stand in if SHA-2 failed, without replacing it. There were 64 submissions, narrowed over three rounds and five years. In 2012 NIST chose Keccak, by Guido Bertoni, Joan Daemen (a co-designer of [AES](/aes-rijndael)), Michaël Peeters and Gilles Van Assche, and FIPS 202 standardised it in 2015 as SHA3-224, SHA3-256, SHA3-384 and SHA3-512, together with two extendable-output functions, SHAKE128 and SHAKE256.

| Finalist | Design |
|---|---|
| BLAKE | HAIFA mode with an add-rotate-XOR core related to ChaCha; the fastest in software, later BLAKE2 and BLAKE3 |
| Grøstl | Wide-pipe Merkle-Damgård built from two AES-like permutations; slower in software |
| JH | Sponge-like, with a bijective compression function |
| Keccak | A sponge on one large permutation |
| Skein | The Threefish block cipher in the UBI chaining mode, by Schneier, Ferguson and others |

All five finalists remained unbroken. NIST chose Keccak for its sponge design, its large security margin, its excellent hardware performance and the flexibility of one permutation serving many purposes. Its distance from SHA-2 was an advantage too: an attack on add-rotate-XOR rounds in a Merkle-Damgård chain is unlikely to carry over to Boolean operations on a large permutation.

## The sponge construction {#sponge}

A **sponge** turns a fixed permutation $\pi$ into a hash, much as CBC or counter mode turns a block cipher into an encryption scheme. It keeps a state of $w$ bits, split into a **rate** of $r$ bits and a **capacity** of $c$ bits, with $r + c = w$, and starts from the all-zero state.

> [!DEFINITION] Sponge
> **Absorb.** Pad the message and cut it into $r$-bit blocks $m_1, m_2, \dots$. For each block, XOR it into the rate part and apply the permutation:
> $$S \leftarrow \pi\bigl(S \oplus (m_i \,\|\, 0^c)\bigr).$$
> **Squeeze.** Output the first $r$ bits of the state. While more output is needed, apply $\pi$ and output the first $r$ bits again.

Only the permutation touches the capacity; it never receives input and is never output. SHA-3 pads with domain bits that tell SHA-3 and SHAKE apart, then a 1, zeros and a final 1: in bytes, `06`, zero bytes and `80` (or the single byte `86`), filling a whole number of rate blocks.

![Two horizontal lines for the state, the rate r above and the capacity c below, each starting from a box holding zero on the left. In the absorbing phase, message blocks m1, m2 and m3 are XORed into the rate part, each followed by a box pi spanning the whole state. In the squeezing phase, output blocks z1 and z2 are read from the rate part with a pi box between them. The capacity line runs only through the pi boxes and is never touched from outside.](figures/sponge.svg)

*Figure 2. A sponge absorbs into the rate and squeezes from the rate; the capacity stays hidden.*

**Where the security comes from.** Generic attacks on a sponge, which treat $\pi$ as a random permutation, need about $2^{c/2}$ calls to $\pi$, because they must make the hidden capacity parts of two states agree. A fixed $n$-bit output adds the usual limits of $2^{n/2}$ for collisions and $2^{n}$ for preimages, and the hash is as strong as the smaller of the two. For SHA3-256, $w = 1600$, $c = 512$ and $r = 1088$, so $c/2 = 256$; collisions cost $2^{128}$, set by the output length, and preimages cost $2^{256}$. Each SHA-3 digest of $n$ bits uses $c = 2n$, so the capacity is never the weak point. A larger $r$ is faster; a larger $c$ is more secure.

| Function | Rate $r$ | Capacity $c$ | Collision security | Output |
|---|---|---|---|---|
| SHA3-224 | 1152 | 448 | 112 | 224 |
| SHA3-256 | 1088 | 512 | 128 | 256 |
| SHA3-384 | 832 | 768 | 192 | 384 |
| SHA3-512 | 576 | 1024 | 256 | 512 |
| SHAKE128 | 1344 | 256 | 128 | any length |
| SHAKE256 | 1088 | 512 | 256 | any length |

The SHAKE rows assume an output long enough not to be the limit, twice the security level or more. A common slip is to read SHAKE128's capacity of 256 bits as 256-bit security; its security is $c/2 = 128$ bits.

**No length extension.** A Merkle-Damgård digest is the whole chaining value, so an attacker can continue the chain from it. A sponge never reveals the capacity, and continuing would require guessing $c$ hidden bits. SHA-3 is therefore immune to length extension, and the MAC $H(k \,\|\, m)$ is secure for it, although standards prefer HMAC or KMAC. A design that exposed the capacity would lose this property.

The sponge from the full program in the next section, with `keccak_f` as the permutation:

```python id="sponge-core"
def sponge(msg, rate, suffix, outlen):
    """rate in bytes; suffix = domain bits plus the first padding 1 (0x06 SHA-3, 0x1F SHAKE)."""
    pad = bytearray(msg + bytes([suffix]) + bytes((-len(msg) - 1) % rate))
    pad[-1] |= 0x80                                 # the final 1 of pad10*1
    A = to_lanes(bytes(200))
    for i in range(0, len(pad), rate):              # absorb: XOR into the rate, permute
        block = bytes(pad[i:i + rate]) + bytes(200 - rate)
        A = keccak_f(to_lanes(bytes(u ^ v for u, v in zip(to_bytes(A), block))))
    out = b""
    while True:                                     # squeeze: read the rate, permute
        out += to_bytes(A)[:rate]
        if len(out) >= outlen:
            return out[:outlen]
        A = keccak_f(A)
```

<Quiz id="q4" />

## Keccak-f[1600] {#keccak-f}

The permutation of SHA-3 is Keccak-f[1600]. Its state is a $5 \times 5$ array of 64-bit **lanes** $A[x, y]$, with $x$ and $y$ running from 0 to 4, so $25 \times 64 = 1600$ bits. One round applies five steps, and there are 24 rounds.

![A five-by-five grid of squares, each a 64-bit lane, with columns labelled x = 0 to 4 and rows labelled y = 0 to 4. The lane at x = 0, y = 0 is shaded and marked as the lane that receives the round constant. One row is outlined to show where chi works, one column to show where theta computes a parity. To the right, a list of the five steps theta, rho, pi, chi and iota, with a note that the round is repeated 24 times.](figures/keccak-state.svg)

*Figure 3. The Keccak-f[1600] state: 25 lanes of 64 bits, and the five steps of a round.*

1. **θ (theta)** XORs into each bit the parities of two neighbouring columns, so each new bit depends on 11 old bits. It is linear.
2. **ρ (rho)** rotates each lane by its own fixed offset; the 25 offsets are all different.
3. **π (pi)** moves the lanes around the grid, lane $(x, y)$ going to $(y, 2x + 3y \bmod 5)$.
4. **χ (chi)** works along each row: $A[x,y] \leftarrow A[x,y] \oplus (\neg A[x+1,y] \wedge A[x+2,y])$, indices modulo 5. It is the only nonlinear step, of algebraic degree 2.
5. **ι (iota)** XORs a round constant into lane $A[0,0]$, so the 24 rounds are not identical copies of each other.

The rotation offsets and round constants come from short public rules (a walk around the grid and a small linear-feedback shift register), which the full program follows. Three rounds already make each output bit a function of all 1600 input bits.

```python id="keccak-round"
def keccak_f(A, rounds=24):
    for rc in RC[24 - rounds:]:
        C = [A[x][0] ^ A[x][1] ^ A[x][2] ^ A[x][3] ^ A[x][4] for x in range(5)]
        D = [C[(x - 1) % 5] ^ rotl(C[(x + 1) % 5], 1) for x in range(5)]
        A = [[A[x][y] ^ D[x] for y in range(5)] for x in range(5)]        # theta
        B = [[0] * 5 for _ in range(5)]
        for x in range(5):
            for y in range(5):                                           # rho, pi
                B[y][(2 * x + 3 * y) % 5] = rotl(A[x][y], RHO[x][y])
        A = [[B[x][y] ^ (~B[(x + 1) % 5][y] & B[(x + 2) % 5][y] & M64)   # chi
              for y in range(5)] for x in range(5)]
        A[0][0] ^= rc                                                    # iota
    return A
```

```text output-of="keccak_toy"
round constants RC[0], RC[23]: 0000000000000001 8000000080008008
SHA3-256('abc') = 3a985da74fe225b2045c172d6bd390bd
                  855f086e3e9d525b46bfe24511431532
FIPS 202 example 'abc' matches: True
SHA3-224: rate 144 bytes, matches hashlib: True
SHA3-256: rate 136 bytes, matches hashlib: True
SHA3-384: rate 104 bytes, matches hashlib: True
SHA3-512: rate  72 bytes, matches hashlib: True
SHAKE128 and SHAKE256, 500 output bytes, match hashlib: True
1 round(s):   22 of 1600 state bits change
2 round(s):  365 of 1600 state bits change
3 round(s):  802 of 1600 state bits change
4 round(s):  773 of 1600 state bits change
```

<details><summary>Full program: Keccak-f[1600], SHA-3 and SHAKE</summary>

```python title="keccak_toy.py"
# Keccak-f[1600], the sponge, SHA-3 and SHAKE, written from FIPS 202 for learning.
# Real systems call a vetted library; this model is checked against hashlib.
import hashlib

M64 = (1 << 64) - 1


def rotl(x, n):
    n %= 64
    return ((x << n) | (x >> (64 - n))) & M64


def lfsr_bit(t):                    # rc(t) of FIPS 202: an LFSR over x^8 + x^6 + x^5 + x^4 + 1
    r = 1
    for _ in range(t % 255):
        r <<= 1
        if r & 0x100:
            r ^= 0x171
    return r & 1


RC = [sum(lfsr_bit(j + 7 * i) << ((1 << j) - 1) for j in range(7)) for i in range(24)]
RHO = [[0] * 5 for _ in range(5)]
x, y = 1, 0
for t in range(24):                 # lane offsets (t+1)(t+2)/2 along the walk (x, y) -> (y, 2x+3y)
    RHO[x][y] = (t + 1) * (t + 2) // 2 % 64
    x, y = y, (2 * x + 3 * y) % 5


def keccak_f(A, rounds=24):
    for rc in RC[24 - rounds:]:
        C = [A[x][0] ^ A[x][1] ^ A[x][2] ^ A[x][3] ^ A[x][4] for x in range(5)]
        D = [C[(x - 1) % 5] ^ rotl(C[(x + 1) % 5], 1) for x in range(5)]
        A = [[A[x][y] ^ D[x] for y in range(5)] for x in range(5)]        # theta
        B = [[0] * 5 for _ in range(5)]
        for x in range(5):
            for y in range(5):                                           # rho, pi
                B[y][(2 * x + 3 * y) % 5] = rotl(A[x][y], RHO[x][y])
        A = [[B[x][y] ^ (~B[(x + 1) % 5][y] & B[(x + 2) % 5][y] & M64)   # chi
              for y in range(5)] for x in range(5)]
        A[0][0] ^= rc                                                    # iota
    return A


def to_lanes(s):                    # 200 bytes -> A[x][y], lane x + 5y, little-endian
    return [[int.from_bytes(s[8 * (x + 5 * y):8 * (x + 5 * y) + 8], "little")
             for y in range(5)] for x in range(5)]


def to_bytes(A):
    return b"".join(A[i % 5][i // 5].to_bytes(8, "little") for i in range(25))


def sponge(msg, rate, suffix, outlen):
    """rate in bytes; suffix = domain bits plus the first padding 1 (0x06 SHA-3, 0x1F SHAKE)."""
    pad = bytearray(msg + bytes([suffix]) + bytes((-len(msg) - 1) % rate))
    pad[-1] |= 0x80                                 # the final 1 of pad10*1
    A = to_lanes(bytes(200))
    for i in range(0, len(pad), rate):              # absorb: XOR into the rate, permute
        block = bytes(pad[i:i + rate]) + bytes(200 - rate)
        A = keccak_f(to_lanes(bytes(u ^ v for u, v in zip(to_bytes(A), block))))
    out = b""
    while True:                                     # squeeze: read the rate, permute
        out += to_bytes(A)[:rate]
        if len(out) >= outlen:
            return out[:outlen]
        A = keccak_f(A)


def sha3(msg, bits):
    return sponge(msg, 200 - 2 * bits // 8, 0x06, bits // 8)


def shake(msg, sec, outlen):
    return sponge(msg, 200 - 2 * sec // 8, 0x1F, outlen)


if __name__ == "__main__":
    print("round constants RC[0], RC[23]:", f"{RC[0]:016x}", f"{RC[23]:016x}")
    print("SHA3-256('abc') =", sha3(b"abc", 256).hex()[:32])
    print("                  " + sha3(b"abc", 256).hex()[32:])
    print("FIPS 202 example 'abc' matches:", sha3(b"abc", 256).hex() ==
          "3a985da74fe225b2045c172d6bd390bd855f086e3e9d525b46bfe24511431532")
    msgs = [bytes(i % 251 for i in range(n)) for n in (0, 1, 71, 72, 135, 136, 137, 167, 168, 300)]
    for bits in (224, 256, 384, 512):
        ok = all(sha3(m, bits) == hashlib.new(f"sha3_{bits}", m).digest() for m in msgs)
        print(f"SHA3-{bits}: rate {200 - bits // 4:3d} bytes, matches hashlib: {ok}")
    ok128 = all(shake(m, 128, 500) == hashlib.shake_128(m).digest(500) for m in msgs)
    ok256 = all(shake(m, 256, 500) == hashlib.shake_256(m).digest(500) for m in msgs)
    print("SHAKE128 and SHAKE256, 500 output bytes, match hashlib:", ok128 and ok256)
    # Diffusion: flip one bit of the state and count changed bits after r rounds.
    for r in (1, 2, 3, 4):
        a = keccak_f(to_lanes(bytes(200)), r)
        b = keccak_f(to_lanes(b"\x01" + bytes(199)), r)
        diff = sum(bin(u ^ v).count("1") for u, v in zip(to_bytes(a), to_bytes(b)))
        print(f"{r} round(s): {diff:4d} of 1600 state bits change")
```

</details>

The model matches the standard's example and `hashlib` for all four SHA-3 sizes and both SHAKEs, including messages ending exactly at a rate boundary. With one state bit flipped, 22 bits differ after 1 round, 365 after 2, and 802 after 3, about half of the 1600.

**Security margin.** Preimage attacks are practical on 3 to 4 rounds and theoretical on 8, leaving a margin of 16 rounds. The best collision attack reaches 6 rounds (Song, Liao and Guo, CRYPTO 2017), a margin of 18. Zero-sum distinguishers do reach the full 24-round permutation, at a cost near $2^{1575}$ operations, which has no bearing on hashing.

<Quiz id="q5" />

## SHA-2 or SHA-3 {#sha2-vs-sha3}

The two standards are built in opposite ways:

| | SHA-2 | SHA-3 |
|---|---|---|
| Structure | Merkle-Damgård | Sponge |
| Operations | Add, rotate, XOR on 32- or 64-bit words | AND, NOT, XOR, rotations on 64-bit lanes |
| Length extension | Vulnerable | Immune |
| Output | Fixed | Fixed, or any length (SHAKE) |
| State | 256 bits (SHA-256) | 1600 bits |
| Hardware | Moderate | Excellent |
| Software speed | about 200 to 500 MB/s | about 150 to 400 MB/s |
| Maturity | Over 20 years | Over 10 years |

SHA-256 is the choice for compatibility, compliance and fast software, especially on processors with SHA instructions. SHA3-256 is the choice for design diversity, for length-extension immunity without HMAC, and for extendable output. Neither is better in every respect, and SHA-3 is a second standard beside SHA-2; it does not replace it.

## Extendable output: SHAKE, cSHAKE, KMAC and TupleHash {#xof}

A sponge can keep squeezing for as long as it is asked to. An **extendable-output function** (XOF) takes a message $m$ and a requested length $d$ and returns $d$ bits: $\mathrm{XOF}(m, d)$ is the first $d$ bits of an endless stream determined by $m$. SHAKE128 and SHAKE256 are the XOFs of FIPS 202, Keccak sponges with capacities of 256 and 512 bits that give 128 and 256 bits of security.

XOFs serve for key derivation, mask generation (inside RSA-OAEP), randomness extraction and domain separation, where distinct prefixes turn one function into several independent ones. For example, a 512-bit key can be taken as

$$
k = \mathrm{SHAKE256}(\text{password} \,\|\, \text{salt},\ 512),
$$

with no truncation and no gluing of several digests. A human-chosen password should first go through a deliberately slow password hash such as Argon2id. One property needs care: a shorter SHAKE output is a prefix of a longer one, so two keys of different lengths drawn from the same input are related.

**NIST SP 800-185** (2016) builds four functions on the same sponge.

- **cSHAKE** $(m, d, N, S)$ adds a function name $N$, reserved for NIST, and an application's customization string $S$; different strings give independent functions, and with both empty cSHAKE is SHAKE.
- **KMAC** is a MAC and a keyed XOF. Writing $\mathrm{enc}(k)$ for the length-prefixed key padded to a full block,

  $$
  \begin{aligned}
  &\mathrm{KMAC256}(k, m, d, S)\\
  &\quad = \mathrm{cSHAKE256}(X, d, \text{"KMAC"}, S),\\
  &X = \mathrm{enc}(k) \,\|\, m \,\|\, \mathrm{right\_enc}(d).
  \end{aligned}
  $$

  The requested length $d$ is part of the input, so a shorter KMAC output is unrelated to a longer one. Since the sponge has no length extension to defend against, KMAC needs none of HMAC's nested structure and is simpler and faster than HMAC-SHA3.
- **TupleHash** hashes a sequence of strings without ambiguity. Hashing a plain concatenation cannot tell `("ab", "c")` from `("a", "bc")`, since both become `abc`. TupleHash writes each string's length in bits before it: `"ab"` is encoded as the bytes `01 10 61 62` (one length byte holding 16, then the string) and `"c"` as `01 08 63`, so the two tuples become different inputs.
- **ParallelHash** hashes the chunks of a long message independently, in parallel if possible, and then hashes the chunk digests.

These encodings in Python, on top of the sponge:

```python id="sp800-core"
def left_encode(x):
    n = max(1, (x.bit_length() + 7) // 8)
    return bytes([n]) + x.to_bytes(n, "big")


def right_encode(x):
    n = max(1, (x.bit_length() + 7) // 8)
    return x.to_bytes(n, "big") + bytes([n])


def encode_string(s):                      # length in bits first: no ambiguity
    return left_encode(8 * len(s)) + s


def bytepad(x, w):
    z = left_encode(w) + x
    return z + bytes(-len(z) % w)


def cshake128(x, outlen, name=b"", custom=b""):
    if not name and not custom:            # empty N and S: plain SHAKE128
        return sponge(x, 168, 0x1F, outlen)
    prefix = bytepad(encode_string(name) + encode_string(custom), 168)
    return sponge(prefix + x, 168, 0x04, outlen)
```

```text output-of="sp800_185"
cSHAKE128 with empty N and S equals SHAKE128: True
cSHAKE128 sample 1 matches: True
KMAC128 sample 1 matches: True
KMAC128 sample 2 matches: True
TupleHash128 sample 1 matches: True
SHA3-256('ab' + 'c') == SHA3-256('a' + 'bc'): True
TupleHash128(('ab', 'c')) == TupleHash128(('a', 'bc')): False
SHAKE256: 64-byte output starts with the 32-byte output: True
KMAC tag changes when the requested length changes: True
```

<details><summary>Full program: cSHAKE128, KMAC128 and TupleHash128</summary>

```python title="sp800_185.py"
# cSHAKE128, KMAC128 and TupleHash128 from NIST SP 800-185, built on the
# Keccak model of this chapter. For learning; real systems use a vetted library.
import hashlib
from keccak_toy import sponge


def left_encode(x):
    n = max(1, (x.bit_length() + 7) // 8)
    return bytes([n]) + x.to_bytes(n, "big")


def right_encode(x):
    n = max(1, (x.bit_length() + 7) // 8)
    return x.to_bytes(n, "big") + bytes([n])


def encode_string(s):                      # length in bits first: no ambiguity
    return left_encode(8 * len(s)) + s


def bytepad(x, w):
    z = left_encode(w) + x
    return z + bytes(-len(z) % w)


def cshake128(x, outlen, name=b"", custom=b""):
    if not name and not custom:            # empty N and S: plain SHAKE128
        return sponge(x, 168, 0x1F, outlen)
    prefix = bytepad(encode_string(name) + encode_string(custom), 168)
    return sponge(prefix + x, 168, 0x04, outlen)


def kmac128(key, x, outlen, custom=b""):
    newx = bytepad(encode_string(key), 168) + x + right_encode(8 * outlen)
    return cshake128(newx, outlen, b"KMAC", custom)


def tuplehash128(parts, outlen, custom=b""):
    z = b"".join(encode_string(p) for p in parts) + right_encode(8 * outlen)
    return cshake128(z, outlen, b"TupleHash", custom)


if __name__ == "__main__":
    data, key = bytes(range(4)), bytes(range(0x40, 0x60))
    print("cSHAKE128 with empty N and S equals SHAKE128:",
          cshake128(data, 32) == hashlib.shake_128(data).digest(32))
    print("cSHAKE128 sample 1 matches:", cshake128(data, 32, custom=b"Email Signature").hex() ==
          "c1c36925b6409a04f1b504fcbca9d82b4017277cb5ed2b2065fc1d3814d5aaf5")
    print("KMAC128 sample 1 matches:", kmac128(key, data, 32).hex() ==
          "e5780b0d3ea6f7d3a429c5706aa43a00fadbd7d49628839e3187243f456ee14e")
    print("KMAC128 sample 2 matches:", kmac128(key, data, 32, b"My Tagged Application").hex() ==
          "3b1fba963cd8b0b59e8c1a6d71888b7143651af8ba0a7070c0979e2811324aa5")
    print("TupleHash128 sample 1 matches:", tuplehash128([bytes(range(3)), bytes(range(16, 22))], 32).hex() ==
          "c5d8786c1afb9b82111ab34b65b2c0048fa64e6d48e263264ce1707d3ffc8ed1")
    print("SHA3-256('ab' + 'c') == SHA3-256('a' + 'bc'):",
          hashlib.sha3_256(b"ab" + b"c").digest() == hashlib.sha3_256(b"a" + b"bc").digest())
    print("TupleHash128(('ab', 'c')) == TupleHash128(('a', 'bc')):",
          tuplehash128([b"ab", b"c"], 32) == tuplehash128([b"a", b"bc"], 32))
    long, short = hashlib.shake_256(b"pw" + b"salt").digest(64), hashlib.shake_256(b"pw" + b"salt").digest(32)
    print("SHAKE256: 64-byte output starts with the 32-byte output:", long[:32] == short)
    print("KMAC tag changes when the requested length changes:",
          kmac128(key, data, 32) != kmac128(key, data, 64)[:32])
```

</details>

The model reproduces the published sample values of SP 800-185 for cSHAKE128, KMAC128 and TupleHash128. The last four lines show two pitfalls: plain concatenation collides where TupleHash does not, and a SHAKE output is a prefix of a longer one while a KMAC output is not.

<Quiz id="q6" />

## BLAKE2 {#blake2}

Without special instructions SHA-2 and SHA-3 are slower in software than file systems, VPNs and password hashing would like, which motivated faster designs.

BLAKE2, by Aumasson, Neves, Wilcox-O'Hearn and Winnerlein (2012), refines BLAKE, one of the five SHA-3 finalists, and has two sizes:

| | BLAKE2b | BLAKE2s |
|---|---|---|
| Target | 64-bit platforms | 32-bit and embedded |
| Word | 64 bits | 32 bits |
| Digest | up to 512 bits | up to 256 bits |
| Block | 128 bytes | 64 bytes |
| Rounds | 12 | 10 |

**HAIFA mode.** Each compression call also takes a counter of the bytes hashed so far and a flag marking the final block. The last block is compressed differently from all others, so a digest cannot start a longer message: BLAKE2 has no length extension.

**The compression function.** The working state is a $4 \times 4$ matrix of 16 words. The top half holds the chaining value and the bottom half holds constants (for BLAKE2b, SHA-512's initial value), with the counter and the final-block flag XORed into the last row. Each round mixes the four columns and then the four diagonals with a function $G$, which is ChaCha's quarter round with two message words added; both descend from Bernstein's Salsa20 family. For BLAKE2b, $G$ on words $a, b, c, d$ with message words $m_x, m_y$ is

$$
\begin{aligned}
a &\leftarrow a + b + m_x, & d &\leftarrow (d \oplus a) \ggg 32,\\
c &\leftarrow c + d, & b &\leftarrow (b \oplus c) \ggg 24,\\
a &\leftarrow a + b + m_y, & d &\leftarrow (d \oplus a) \ggg 16,\\
c &\leftarrow c + d, & b &\leftarrow (b \oplus c) \ggg 63.
\end{aligned}
$$

A fixed table chooses, for each round, which message words feed which $G$. At the end each chaining word is XORed with both halves of the matrix, a feed-forward like SHA-256's.

```python id="blake2-core"
def G(v, a, b, c, d, x, y):                 # the quarter round, as in ChaCha
    v[a] = (v[a] + v[b] + x) & M64; v[d] = rotr(v[d] ^ v[a], 32)
    v[c] = (v[c] + v[d]) & M64;     v[b] = rotr(v[b] ^ v[c], 24)
    v[a] = (v[a] + v[b] + y) & M64; v[d] = rotr(v[d] ^ v[a], 16)
    v[c] = (v[c] + v[d]) & M64;     v[b] = rotr(v[b] ^ v[c], 63)


def compress(h, block, count, last):
    global calls
    calls += 1
    m = [int.from_bytes(block[8 * i:8 * i + 8], "little") for i in range(16)]
    v = h + IV                              # a 4x4 matrix of 64-bit words
    v[12] ^= count & M64                    # HAIFA: bytes hashed so far
    v[13] ^= count >> 64
    if last:
        v[14] ^= M64                        # finalisation flag
    for r in range(12):
        s = SIGMA[r % 10]
        for i, (a, b, c, d) in enumerate([(0, 4, 8, 12), (1, 5, 9, 13), (2, 6, 10, 14), (3, 7, 11, 15),
                                          (0, 5, 10, 15), (1, 6, 11, 12), (2, 7, 8, 13), (3, 4, 9, 14)]):
            G(v, a, b, c, d, m[s[2 * i]], m[s[2 * i + 1]])
    return [h[i] ^ v[i] ^ v[i + 8] for i in range(8)]   # feed-forward
```

**A built-in keyed mode.** BLAKE2 takes a key directly: the key, padded to a full block, is compressed first, and its length goes into the parameter word, so no HMAC wrapper is needed. The full program builds HMAC on the same model for a 100-byte message: keyed BLAKE2b uses 2 compression calls and HMAC-BLAKE2b uses 4. With the state after the key blocks cached, as libraries do, the counts are 1 and 2: the keyed mode saves the compression of HMAC's outer pass. The libsodium library and the WireGuard VPN use it.

<details><summary>Full program: BLAKE2b and its keyed mode</summary>

```python title="blake2b_toy.py"
# BLAKE2b written from RFC 7693 for learning, with its keyed mode.
# Real systems call a vetted library; this model is checked against hashlib and hmac.
import hashlib
import hmac
from math import isqrt

M64 = (1 << 64) - 1
IV = [isqrt(p << 128) & M64 for p in (2, 3, 5, 7, 11, 13, 17, 19)]   # SHA-512's initial value
SIGMA = [list(range(16)),
         [14, 10, 4, 8, 9, 15, 13, 6, 1, 12, 0, 2, 11, 7, 5, 3],
         [11, 8, 12, 0, 5, 2, 15, 13, 10, 14, 3, 6, 7, 1, 9, 4],
         [7, 9, 3, 1, 13, 12, 11, 14, 2, 6, 5, 10, 4, 0, 15, 8],
         [9, 0, 5, 7, 2, 4, 10, 15, 14, 1, 11, 12, 6, 8, 3, 13],
         [2, 12, 6, 10, 0, 11, 8, 3, 4, 13, 7, 5, 15, 14, 1, 9],
         [12, 5, 1, 15, 14, 13, 4, 10, 0, 7, 6, 3, 9, 2, 8, 11],
         [13, 11, 7, 14, 12, 1, 3, 9, 5, 0, 15, 4, 8, 6, 2, 10],
         [6, 15, 14, 9, 11, 3, 0, 8, 12, 2, 13, 7, 1, 4, 10, 5],
         [10, 2, 8, 4, 7, 6, 1, 5, 15, 11, 9, 14, 3, 12, 13, 0]]
calls = 0


def rotr(x, n):
    return ((x >> n) | (x << (64 - n))) & M64


def G(v, a, b, c, d, x, y):                 # the quarter round, as in ChaCha
    v[a] = (v[a] + v[b] + x) & M64; v[d] = rotr(v[d] ^ v[a], 32)
    v[c] = (v[c] + v[d]) & M64;     v[b] = rotr(v[b] ^ v[c], 24)
    v[a] = (v[a] + v[b] + y) & M64; v[d] = rotr(v[d] ^ v[a], 16)
    v[c] = (v[c] + v[d]) & M64;     v[b] = rotr(v[b] ^ v[c], 63)


def compress(h, block, count, last):
    global calls
    calls += 1
    m = [int.from_bytes(block[8 * i:8 * i + 8], "little") for i in range(16)]
    v = h + IV                              # a 4x4 matrix of 64-bit words
    v[12] ^= count & M64                    # HAIFA: bytes hashed so far
    v[13] ^= count >> 64
    if last:
        v[14] ^= M64                        # finalisation flag
    for r in range(12):
        s = SIGMA[r % 10]
        for i, (a, b, c, d) in enumerate([(0, 4, 8, 12), (1, 5, 9, 13), (2, 6, 10, 14), (3, 7, 11, 15),
                                          (0, 5, 10, 15), (1, 6, 11, 12), (2, 7, 8, 13), (3, 4, 9, 14)]):
            G(v, a, b, c, d, m[s[2 * i]], m[s[2 * i + 1]])
    return [h[i] ^ v[i] ^ v[i + 8] for i in range(8)]   # feed-forward


def blake2b(msg, outlen=64, key=b""):
    h = IV[:]
    h[0] ^= (1 << 24) ^ (1 << 16) ^ (len(key) << 8) ^ outlen   # parameter block: depth 1, fanout 1
    data = (key + bytes(128 - len(key)) if key else b"") + msg
    blocks = [data[i:i + 128] for i in range(0, len(data), 128)] or [b""]
    for i, blk in enumerate(blocks[:-1]):
        h = compress(h, blk, 128 * (i + 1), False)
    h = compress(h, blocks[-1] + bytes(128 - len(blocks[-1])), len(data), True)
    return b"".join(x.to_bytes(8, "little") for x in h)[:outlen]


def hmac_blake2b(key, msg):                 # HMAC built on the model, to count its work
    k0 = key + bytes(128 - len(key))
    inner = blake2b(bytes(b ^ 0x36 for b in k0) + msg)
    return blake2b(bytes(b ^ 0x5C for b in k0) + inner)


if __name__ == "__main__":
    print("RFC 7693 example BLAKE2b-512('abc') matches:", blake2b(b"abc").hex() ==
          "ba80a53f981c4d0d6a2797b69f12f6e94c212f14685ac4b74b12bb6fdbffa2d1"
          "7d87c5392aab792dc252d5de4533cc9518d38aa8dbf1925ab92386edd4009923")
    msgs = [bytes(i % 253 for i in range(n)) for n in (0, 1, 127, 128, 129, 255, 256, 300)]
    print("unkeyed, 64 and 32 bytes, matches hashlib:",
          all(blake2b(m, o) == hashlib.blake2b(m, digest_size=o).digest() for m in msgs for o in (64, 32)))
    key = bytes(range(32))
    print("keyed mode matches hashlib:",
          all(blake2b(m, 32, key) == hashlib.blake2b(m, digest_size=32, key=key).digest() for m in msgs))
    print("HMAC model matches the hmac module:",
          all(hmac_blake2b(key, m) == hmac.new(key, m, hashlib.blake2b).digest() for m in msgs))
    msg = bytes(100)
    calls = 0
    blake2b(msg, 32, key)
    keyed = calls
    calls = 0
    hmac_blake2b(key, msg)
    print(f"100-byte message: keyed BLAKE2b {keyed} compressions, HMAC-BLAKE2b {calls}")
    print(f"after the key blocks are cached: keyed {keyed - 1}, HMAC {calls - 2}")
```

```text output-of="blake2b_toy"
RFC 7693 example BLAKE2b-512('abc') matches: True
unkeyed, 64 and 32 bytes, matches hashlib: True
keyed mode matches hashlib: True
HMAC model matches the hmac module: True
100-byte message: keyed BLAKE2b 2 compressions, HMAC-BLAKE2b 4
after the key blocks are cached: keyed 1, HMAC 2
```

</details>

**Speed and security.** In software BLAKE2b is faster than MD5: about 700 to 1000 MB/s, against 200 to 500 MB/s for SHA-256 without SHA-NI. When the processor has SHA-NI, SHA-256 catches up and can win. The best attack on BLAKE-256, the version of BLAKE that BLAKE2s descends from, reaches 2.5 of its 14 rounds. BLAKE2 is used in the Argon2 password hash, in WireGuard, in file systems and in version-control systems.

## BLAKE3, KangarooTwelve and Whirlpool {#blake3}

**BLAKE3** (O'Connor, Aumasson, Neves and Wilcox-O'Hearn, 2020) reorganises hashing as a tree. The input is cut into chunks of 1 KiB, each chunk is hashed on its own with a compression function like BLAKE2s's reduced to 7 rounds, and pairs of chunk results are combined, level by level, in a binary Merkle tree up to one root. Figure 4 shows an 8 KiB input: 8 chunks, then 4, 2 and 1 parent nodes, 7 parents in all. A chain would compress the chunks one after another; the tree lets SIMD lanes and cores work on all 8 at once, followed by only 3 levels of parents. The root can also be squeezed for any amount of output, so BLAKE3 is an XOF.

![Eight boxes in a row labelled C0 to C7, each a 1 KiB chunk compressed on its own. Above them four parent boxes each combine two neighbouring chunks, above those two parent boxes each combine two of the four, and at the top a single root box combines the two and produces the digest or any amount of extended output. A side note says all eight chunks can be hashed in parallel and the tree has three levels of parents.](figures/blake3-tree.svg)

*Figure 4. BLAKE3 hashes chunks independently and merges them in a binary tree.*

On one core BLAKE3 is 3 to 5 times faster than BLAKE2b, and it scales almost linearly across cores, past 10 GB/s on a desktop processor: the fastest general-purpose cryptographic hash. Its fewer rounds leave a smaller security margin, and it is not standardised by NIST, so where NIST compliance is required the answer stays SHA-256 or SHA-3.

**KangarooTwelve** (K12) does the same for Keccak: the permutation with 12 rounds instead of 24, in a tree mode, implemented in the Keccak team's XKCP library. **TurboSHAKE** is the 12-round sponge underneath it, with minimal domain separation. **Whirlpool**, a 512-bit hash in the Miyaguchi-Preneel mode over an AES-like block cipher, is standardised in ISO/IEC 10118-3 but slower than SHA-512 and rarely used.

<Quiz id="q7" />

## Choosing a hash and planning for change {#choosing}

| Need | Choose |
|---|---|
| NIST or regulatory compliance | SHA-256 or SHA3-256 |
| Highest speed on one core | BLAKE3 |
| Speed on 64-bit machines, no NIST requirement | BLAKE2b |
| 32-bit or embedded processors | BLAKE2s |
| Extendable output | SHAKE256 or BLAKE3 |
| A design independent of SHA-2 | SHA3-256 |
| Hash-based post-quantum signatures | SHA-256 or SHAKE256 |

MD5 and SHA-1 have no place in any security use, though they remain fine as legacy checksums or cache keys.

**Hash agility** means being able to switch hash functions without redesigning the system. It needs an algorithm identifier stored or sent with every digest, as TLS does by naming the hash inside each signature algorithm identifier; an API that takes the algorithm as a parameter, as Python's `hashlib.new(name)` does, so that a configuration change switches the hash; and room for long outputs, because cutting a long digest down is easy while lengthening a short one is impossible. Adding agility later costs far more than building it in. Git names every object by its SHA-1 digest; its move to SHA-256 began in 2020 and is still under way, because billions of existing objects and every tool that reads them must follow.

**Side channels.** Hash computations usually take time independent of the data, since they use no secret-indexed tables. The risks lie around them: an early-exit comparison of a MAC tag leaks how many bytes matched (use `hmac.compare_digest`); a secret input's length changes the number of blocks and so the time; and hardware leaks through power and electromagnetic emissions, countered by masking and shuffling, as the chapter on [hashes and MACs in hardware](/hashes-macs-and-lightweight-aead) explains.

> [!DEEPER] Going deeper: hashes against quantum computers
> Grover's search finds a preimage of an $n$-bit hash in about $2^{n/2}$ steps instead of $2^{n}$, so a 256-bit hash keeps 128-bit preimage resistance. The Brassard-Høyer-Tapp algorithm finds collisions in about $2^{n/3}$ steps, which puts SHA-256's collision resistance near $2^{85}$. NIST considers that acceptable, because the algorithm needs an enormous quantum memory and its real overhead is large; an application that wants a full 128 bits of collision resistance even under this attack uses SHA-384 or SHA3-384. The everyday defaults stay the same: SHA-256 as the hash, HMAC in place of $H(k \,\|\, m)$ for MACs, HKDF to derive keys, and Argon2id for passwords.

<Quiz id="q8" />

## A last exercise: a custom sponge {#last-exercise}

A designer builds a sponge hash on Keccak-f[1600] that must resist every generic attack up to 160 bits of security and outputs 320 bits. What capacity and rate does it need? How many calls to the permutation does it make to hash a 1,000,000-byte file, compared with SHA3-256, and how do the two compare in collision and preimage security?

> [!SOLUTION] Show solution
>
> 1. Generic sponge attacks cost $2^{c/2}$, so $c = 2 \times 160 = 320$ bits and $r = 1600 - 320 = 1280$ bits, which is 160 bytes per call.
> 2. Padding adds at least one byte, so the file needs
>
>    $$
>    \left\lceil \frac{1\,000\,001}{160} \right\rceil = 6251
>    $$
>
>    absorbing calls. The 320-bit output fits in one 1280-bit squeeze, so no extra call is needed.
> 3. SHA3-256 has $r = 1088$ bits, or 136 bytes, and needs $\lceil 1\,000\,001 / 136 \rceil = 7353$ calls.
> 4. SHA3-256 makes $7353 / 6251 \approx 1.18$ times as many calls, so the custom sponge is about 18% faster.
> 5. Its collision security is $\min(320/2, 160) = 160$ bits, above SHA3-256's 128, but its preimage security is $\min(320, 160) = 160$ bits, below SHA3-256's 256. A smaller capacity buys speed and is paid for in preimage resistance.

The [next chapter](/applications-of-hash-functions) puts these hash functions to work in the systems that rely on them.

## Sources {#sources}

- NIST FIPS 180-4, "Secure Hash Standard (SHS)", 2015.
- NIST FIPS 202, "SHA-3 Standard: Permutation-Based Hash and Extendable-Output Functions", 2015.
- NIST SP 800-185, "SHA-3 Derived Functions: cSHAKE, KMAC, TupleHash and ParallelHash", 2016.
- Rivest, RFC 1321, "The MD5 Message-Digest Algorithm", 1992.
- Wang and Yu, "How to Break MD5 and Other Hash Functions", EUROCRYPT 2005.
- Wang, Yin and Yu, "Finding Collisions in the Full SHA-1", CRYPTO 2005.
- Stevens, Lenstra and de Weger, "Chosen-Prefix Collisions for MD5 and Colliding X.509 Certificates for Different Identities", EUROCRYPT 2007.
- Stevens, Sotirov, Appelbaum, Lenstra, Molnar, Osvik and de Weger, "Short Chosen-Prefix Collisions for MD5 and the Creation of a Rogue CA Certificate", CRYPTO 2009 (the rogue certificate authority).
- Stevens, "Counter-Cryptanalysis", CRYPTO 2013.
- Stevens, Bursztein, Karpman, Albertini and Markov, "The First Collision for Full SHA-1", CRYPTO 2017.
- Leurent and Peyrin, "SHA-1 is a Shambles", USENIX Security 2020.
- Mendel, Nad and Schläffer, "Improving Local Collisions: New Attacks on Reduced SHA-256", EUROCRYPT 2013.
- Khovratovich, Rechberger and Savelieva, "Bicliques for Preimages: Attacks on Skein-512 and the SHA-2 Family", FSE 2012.
- Bertoni, Daemen, Peeters and Van Assche, "Keccak", EUROCRYPT 2013.
- Song, Liao and Guo, "New Collision Attacks on Round-Reduced Keccak", CRYPTO 2017.
- Aumasson, Neves, Wilcox-O'Hearn and Winnerlein, "BLAKE2: Simpler, Smaller, Fast as MD5", ACNS 2013.
- Saarinen and Aumasson, RFC 7693, "The BLAKE2 Cryptographic Hash and Message Authentication Code (MAC)", 2015.
- O'Connor, Aumasson, Neves and Wilcox-O'Hearn, "BLAKE3: One Function, Fast Everywhere", 2020.
- The Git Project, "hash-function-transition", 2020.
