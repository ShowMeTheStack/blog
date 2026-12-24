---
title: "Modes of Operation: ECB, CBC and the Classical Modes"
slug: "ecb-cbc-and-classical-modes"
date: "2026-12-24"
updated: "2026-12-24"
description: "How a block cipher that handles one 16-byte block becomes a scheme for whole messages: PKCS#7 padding, why ECB leaks, how CBC chains blocks and what its IV must be, the padding oracle attack, and the older OFB and CFB modes."
tags: [cryptography, modes-of-operation, ecb, cbc, pkcs7, padding-oracle, ofb, cfb]
series: "cryptography"
series_order: 21
teaches: [modes-of-operation, pkcs7-padding, ecb-mode, cbc-mode, cbc-iv-requirements, padding-oracle-attack, ofb-mode, cfb-mode]
mentions: [ind-cpa, pseudorandom-permutation, birthday-bound, aes, ctr-mode, aead, encrypt-then-mac, beast-attack, lucky-thirteen]
prerequisites: [block-ciphers-and-spn, aes-rijndael, indistinguishability-and-unforgeability]
merged_from: []
---

AES, like every block cipher, permutes 16-byte blocks under a key: one 128-bit block goes in and one comes out. An email, a web page or a disk sector is longer than that, and its length is rarely a multiple of 16 bytes. A **mode of operation** is the recipe that turns the one-block cipher into a scheme for messages of any length. The recipe matters as much as the cipher, because a poor mode leaks the structure of a message even when the block cipher inside it is perfect.

This chapter covers the classical modes, ECB, CBC, OFB and CFB, and the padding that ECB and CBC need. Its central attack, the padding oracle, shows how one bit of information in an error message can give away a whole plaintext. Counter mode, the modern default, has the [next chapter](/counter-mode-and-malleability) to itself.

**Prerequisites:** block ciphers as [pseudorandom permutations](/block-ciphers-and-spn#prp), the [birthday bound](/block-ciphers-and-spn#birthday), [AES](/aes-rijndael), and the IND-CPA game from [indistinguishability and unforgeability](/indistinguishability-and-unforgeability).

## From one block to a whole message {#why-modes}

Write $E_k:\{0,1\}^n \to \{0,1\}^n$ for a block cipher with key $k$, and $D_k$ for its inverse. For AES, $n = 128$ bits, which is 16 bytes, so a plaintext of $\ell$ bytes occupies $\lceil \ell/16 \rceil$ blocks. A 40-byte message needs 3 blocks, and a 1000-byte message needs 63.

> [!DEFINITION] Mode of operation
> A mode of operation is an algorithm that encrypts a message of many blocks using a block cipher $E_k$ as a component, usually together with an initialisation vector (IV) or a nonce, and a matching algorithm that decrypts.

![A 40-byte message at the top is split into three 16-byte blocks m1, m2 and m3; the last 8 bytes of m3 are padding. The blocks enter a box labelled mode of operation, which takes an IV or nonce from the left and the block cipher E_k from the right. Out come the IV followed by the ciphertext blocks c1, c2 and c3.](figures/mode-pipeline.svg)

*Figure 1. A mode of operation takes the message blocks, the block cipher and an IV or nonce, and produces the ciphertext.*

Modes are older than AES. The National Bureau of Standards, the agency now called NIST, standardised four of them for DES in FIPS 81 in 1980: ECB, CBC, OFB and CFB. In 2001, NIST Special Publication 800-38A restated the four for any approved block cipher and added counter mode (CTR). Modes that also authenticate, such as CCM and GCM, came in later publications of the same series.

Every mode answers three design questions:

1. **How are the blocks connected?** Each block can be encrypted on its own, or each can depend on the blocks before it.
2. **Where does randomness enter?** A mode can take a random IV, a nonce that must never repeat under one key, or nothing at all.
3. **What happens at the end?** Some modes need the message padded to a whole number of blocks; others produce exactly as many ciphertext bytes as there are plaintext bytes.

**The security goal.** The target for a mode is IND-CPA security for messages of many blocks. The adversary may ask for encryptions of messages of its choice. It then submits two messages $m_0$ and $m_1$ of equal length, which may span many blocks, is handed the ciphertext of one of the two, and must say which. The mode is secure if no efficient adversary does noticeably better than a coin toss, for any block cipher that is a good pseudorandom permutation.

One consequence follows at once. If encryption is deterministic, the adversary asks for the encryption of $m_0$ before the challenge and compares it with the challenge ciphertext: if they are equal, the challenge was $m_0$. So no deterministic scheme can be IND-CPA secure, and every CPA-secure mode draws a random IV or takes a nonce that changes from message to message. IND-CPA also says nothing about an attacker who modifies ciphertexts. Protection against that needs authenticated encryption with associated data (AEAD), which keeps the message confidential, detects any change to the ciphertext and also authenticates data sent in the clear, such as packet headers. AEAD is the subject of a later chapter.

## Padding the last block {#padding}

ECB and CBC feed whole blocks to $E_k$, so the message must first be stretched to a multiple of the block size. The receiver must be able to remove the padding without any doubt about where the message ends.

> [!DEFINITION] PKCS#7 padding
> For a block size of $n$ bytes and a message of $\ell$ bytes, append $p = n - (\ell \bmod n)$ bytes, each with the value $p$. Then $1 \le p \le n$, and when $\ell$ is already a multiple of $n$ a whole extra block of $n$ bytes is added.

With $n = 16$:

- a 13-byte message gets $16 - 13 = 3$ bytes, each `0x03`;
- a 16-byte message gets a full block of 16 bytes, each `0x10`, which is 16 in hexadecimal;
- a 31-byte message gets $16 - 15 = 1$ byte, `0x01`.

The extra block in the middle case looks wasteful, but it is what makes removal unambiguous. The receiver reads the last byte $p$, checks that the last $p$ bytes all equal $p$, and removes them. If a 16-byte message that happened to end in `0x01` were sent without padding, the receiver could not tell it from a 15-byte message with one byte of padding. The program checks the three examples and shows two endings that are rejected.

<details><summary>Full program: PKCS#7 padding and unpadding</summary>

```python title="pkcs7.py"
# PKCS#7 padding for 16-byte blocks, for learning only.
def pad(m, n=16):
    p = n - len(m) % n              # 1 to n bytes, each of value p
    return m + bytes([p]) * p

def unpad(m, n=16):
    p = m[-1]
    if not 1 <= p <= n or m[-p:] != bytes([p]) * p:
        raise ValueError("bad padding")
    return m[:-p]

for length in (13, 16, 31):
    m = b"A" * length
    padded = pad(m)
    tail = padded[length:]
    print(f"{length:2} bytes -> {len(padded):2} bytes, added {len(tail):2} x {tail[0]:#04x}")
    assert unpad(padded) == m

for bad in (b"A" * 15 + b"\x00", b"A" * 14 + b"\x01\x02"):
    try:
        unpad(bad)
    except ValueError as e:
        print(bad[-2:].hex(), "->", e)
```

```text id="pkcs7-out"
13 bytes -> 16 bytes, added  3 x 0x03
16 bytes -> 32 bytes, added 16 x 0x10
31 bytes -> 32 bytes, added  1 x 0x01
4100 -> bad padding
0102 -> bad padding
```

</details>

A last byte of zero can never be valid, and a last byte of 2 needs the byte before it to be 2 as well.

Other paddings exist:

- **ISO/IEC 7816-4 padding** appends the byte `0x80` and then zero bytes up to the block boundary. The receiver strips the trailing zeros and then the `0x80`. This is unambiguous because the marker byte is always present.
- **Zero padding** appends zero bytes only. It is ambiguous when the message itself may end in zeros, so it is used only when the length is known by other means.
- **Ciphertext stealing** avoids padding altogether. The last two blocks are processed together, the short final block filling itself up with bits taken from the ciphertext block before it, so that the ciphertext is exactly as long as the plaintext. The price is more intricate code at the end of the message.

Modes that use the block cipher to make a keystream, which are CTR, OFB and CFB, need no padding at all. They XOR the plaintext with as many keystream bytes as it has and discard the rest.

> [!WARNING]
> Padding by itself is harmless. The danger lies in checking it. If a receiver reveals whether the padding of a decrypted message was valid, through a distinct error message or a measurable difference in time, an attacker can use that single bit to decrypt everything. This is the [padding oracle attack](#padding-oracle). AEAD schemes avoid the problem because they verify the ciphertext before anything is decrypted or unpadded.

<Quiz id="q1" />

## ECB: every block on its own {#ecb}

The simplest mode encrypts each block independently under the same key:

$$
c_i = E_k(m_i), \qquad m_i = D_k(c_i).
$$

Electronic codebook mode (ECB) is named after a codebook: for a fixed key, each possible plaintext block has one fixed ciphertext block, as if it were looked up in an enormous table. That is the whole problem. ECB is deterministic, so encrypting one message twice under one key yields identical ciphertexts, and two equal plaintext blocks anywhere in a message give two equal ciphertext blocks.

> [!THEOREM] ECB is not IND-CPA secure
> For every block cipher $E$, some adversary wins the IND-CPA game against ECB with advantage 1, without making any encryption queries.

> [!PROOF]
> Pick two different blocks $B \ne B'$. The adversary submits $m_0 = B \| B$ and $m_1 = B \| B'$ and receives $c = c_1 \| c_2$. If $m_0$ was encrypted, both blocks are $E_k(B)$, so $c_1 = c_2$. If $m_1$ was encrypted, $c_1 = E_k(B)$ and $c_2 = E_k(B')$, and these differ because $E_k$ is a permutation and $B \ne B'$. The adversary answers 0 when $c_1 = c_2$ and 1 otherwise, and it is always right.

The proof never looks inside $E_k$. A flawless block cipher in ECB mode fails exactly as badly as a weak one, because the weakness is in the mode.

The program below implements ECB on top of a from-scratch AES-128. That AES, like every program in this chapter, is written for learning; real systems use a vetted library. The program first reproduces the ECB example of SP 800-38A. It then encrypts a tiny picture, a grid of 6 by 5 pixels in which each pixel is a whole 16-byte block, `0xff` bytes for white and `0x00` bytes for black, and prints the first byte of each ciphertext block in the picture's layout.

```python title="ecb.py"
# ECB mode over AES-128, for learning only.
from aes128 import encrypt_block, decrypt_block

def ecb_encrypt(key, m):            # m is a whole number of 16-byte blocks
    return b"".join(encrypt_block(key, m[i:i + 16]) for i in range(0, len(m), 16))

def ecb_decrypt(key, c):
    return b"".join(decrypt_block(key, c[i:i + 16]) for i in range(0, len(c), 16))

key = bytes.fromhex("2b7e151628aed2a6abf7158809cf4f3c")      # SP 800-38A, F.1.1
pt = bytes.fromhex("6bc1bee22e409f96e93d7e117393172aae2d8a571e03ac9c9eb76fac45af8e51")
ct = ecb_encrypt(key, pt)
print("F.1.1 matches:", ct.hex() == "3ad77bb40d7a3660a89ecaf32466ef97"
      "f5d3d58503b9699de785895a96fdbaaf", ecb_decrypt(key, ct) == pt)

picture = ["......", ".####.", "..##..", "..##..", "......"]
pixels = {".": b"\xff" * 16, "#": b"\x00" * 16}           # one block per pixel
image = b"".join(pixels[ch] for row in picture for ch in row)
enc = ecb_encrypt(key, image)
for r in range(len(picture)):                              # first byte of each block
    print(" ".join(f"{enc[16 * (6 * r + j)]:02x}" for j in range(6)))
```

```text id="ecb-out"
F.1.1 matches: True True
8a 8a 8a 8a 8a 8a
8a 7d 7d 7d 7d 8a
8a 8a 7d 7d 8a 8a
8a 8a 7d 7d 8a 8a
8a 8a 8a 8a 8a 8a
```

The T-shaped picture is still perfectly visible in the ciphertext. Every white pixel became the same block, beginning `8a`, and every black pixel became another, beginning `7d`. An observer who knows nothing about the key still sees the shape.

<details><summary>Full program: the AES-128 used by every program in this chapter</summary>

```python title="aes128.py"
# AES-128 (FIPS 197) for learning only; real systems use a vetted library.
def mul(a, b):                      # multiplication in GF(2^8)
    r = 0
    while b:
        r ^= a if b & 1 else 0
        a = (a << 1) ^ (0x11B if a & 0x80 else 0)
        b >>= 1
    return r

def affine(x):                      # the S-box's affine map, constant 0x63
    r = x
    for k in (1, 2, 3, 4):
        r ^= ((x << k) | (x >> (8 - k))) & 0xFF
    return r ^ 0x63

INV = [0] + [next(y for y in range(1, 256) if mul(x, y) == 1) for x in range(1, 256)]
SBOX = [affine(INV[x]) for x in range(256)]
ISBOX = [SBOX.index(y) for y in range(256)]

def expand(key):                    # 11 round keys of 16 bytes
    w, rc = list(key), 1
    while len(w) < 176:
        t = w[-4:]
        if len(w) % 16 == 0:
            t = [SBOX[t[1]] ^ rc, SBOX[t[2]], SBOX[t[3]], SBOX[t[0]]]
            rc = mul(rc, 2)
        w += [a ^ b for a, b in zip(w[-16:-12], t)]
    return [w[i:i + 16] for i in range(0, 176, 16)]

def shift(s, d):                    # row r of the column-major state moves left by d*r
    return [s[r + 4 * ((c + d * r) % 4)] for c in range(4) for r in range(4)]

def mix(s, m):
    return [mul(s[4 * c], m[-r % 4]) ^ mul(s[4 * c + 1], m[(1 - r) % 4])
            ^ mul(s[4 * c + 2], m[(2 - r) % 4]) ^ mul(s[4 * c + 3], m[(3 - r) % 4])
            for c in range(4) for r in range(4)]

def xor(a, b):
    return bytes(x ^ y for x, y in zip(a, b))

def encrypt_block(key, block):
    ks = expand(key)
    s = list(xor(block, ks[0]))
    for r in range(1, 11):
        s = shift([SBOX[b] for b in s], 1)
        s = list(xor(mix(s, (2, 3, 1, 1)) if r < 10 else s, ks[r]))
    return bytes(s)

def decrypt_block(key, block):
    ks = expand(key)
    s = list(xor(block, ks[10]))
    for r in range(9, -1, -1):
        s = list(xor([ISBOX[b] for b in shift(s, -1)], ks[r]))
        s = mix(s, (14, 11, 13, 9)) if r > 0 else s
    return bytes(s)

if __name__ == "__main__":          # FIPS 197, Appendix C.1
    k = bytes(range(16))
    p = bytes.fromhex("00112233445566778899aabbccddeeff")
    c = encrypt_block(k, p)
    print(c.hex(), c.hex() == "69c4e0d86a7b0430d8cdb78070b4c55a")
    print(decrypt_block(k, c) == p)
```

```text id="aes128-out"
69c4e0d86a7b0430d8cdb78070b4c55a True
True
```

</details>

## Where ECB has leaked {#ecb-in-practice}

The best-known picture of the problem is the "ECB penguin". The Linux mascot Tux, stored as an uncompressed bitmap and encrypted with ECB, still shows a clear outline of the penguin, because large areas of one colour become large areas of one repeated ciphertext block. The grid above is a miniature of the same effect. The hardware-security series shows [the same leak in encrypted memory](/cipher-modes-for-memory-and-storage#ecb).

Real data leaks the same way. In 2013 attackers copied an Adobe database of about 153 million user records. The passwords in it had been encrypted with Triple DES in ECB mode instead of being hashed, so identical passwords produced identical ciphertext blocks. Counting how often each ciphertext occurred, and reading the password hints stored beside the records, was enough to work out the most popular passwords without ever touching the key. This is frequency analysis, the oldest attack on substitution ciphers, applied to 8-byte blocks.

ECB is acceptable in one narrow situation: when every plaintext block is independently random and no block is ever repeated, as in a list of freshly generated random keys. Then determinism has nothing to reveal. Outside that case it should not be used. It keeps turning up because some libraries choose it when the programmer names no mode, and because developers confuse a block cipher, which transforms one block, with an encryption scheme, which protects messages.

<Quiz id="q2" />

## CBC: chaining the blocks {#cbc}

Cipher block chaining (CBC) removes ECB's determinism in two ways: a random IV makes each message start differently, and every plaintext block is mixed with the previous ciphertext block before it is encrypted.

> [!DEFINITION] CBC mode
> Choose $\mathrm{IV}$ uniformly at random from $\{0,1\}^n$, set $c_0 = \mathrm{IV}$, and for $i = 1, \dots, t$ compute
> $$c_i = E_k(m_i \oplus c_{i-1}).$$
> The ciphertext is $\mathrm{IV} \| c_1 \| \cdots \| c_t$. Decryption computes $m_i = D_k(c_i) \oplus c_{i-1}$.

![Two diagrams of three columns. Top, ECB: m1, m2 and m3 each go straight down through their own E_k box to c1, c2 and c3, with nothing joining the columns. Bottom, CBC: the IV is XORed into m1 before the first E_k box; the output c1 is sent and also carried to the right, where it is XORed into m2 before the second E_k box, and c2 is carried into m3 in the same way.](figures/ecb-cbc.svg)

*Figure 2. ECB encrypts each block alone; CBC XORs each block with the previous ciphertext block, starting from the IV.*

For a two-block message the definition reads $c_1 = E_k(m_1 \oplus \mathrm{IV})$ and $c_2 = E_k(m_2 \oplus c_1)$. A new IV changes the input to the first call of $E_k$, so $c_1$ changes; that changes the input to the second call, so $c_2$ changes too, and so on down the message. Two equal plaintext blocks no longer give equal ciphertext blocks, because each is XORed with a different predecessor.

The IV travels in the clear in front of the ciphertext. The receiver needs it, and it is not a secret. What it must be is **unpredictable**: an attacker must not be able to guess the IV of a future message before choosing that message's content. A merely unique IV, such as a message counter, is not enough, as the [predictable-IV attack](#predictable-iv) shows.

```python title="cbc.py"
# CBC mode over AES-128, for learning only.
from aes128 import encrypt_block, decrypt_block, xor

def cbc_encrypt(key, iv, m):        # returns IV || c1 || ... || ct
    out = [iv]
    for i in range(0, len(m), 16):
        out.append(encrypt_block(key, xor(m[i:i + 16], out[-1])))
    return b"".join(out)

def cbc_decrypt(key, c):            # each block needs only c[i-1] and c[i]
    return b"".join(xor(decrypt_block(key, c[i:i + 16]), c[i - 16:i])
                    for i in range(16, len(c), 16))

key, iv = bytes.fromhex("2b7e151628aed2a6abf7158809cf4f3c"), bytes(range(16))  # SP 800-38A F.2.1
pt = bytes.fromhex("6bc1bee22e409f96e93d7e117393172aae2d8a571e03ac9c9eb76fac45af8e51")
ct = cbc_encrypt(key, iv, pt)
print("F.2.1 matches:", ct[16:].hex() == "7649abac8119b246cee98e9b12e9197d"
      "5086cb9b507219ee95db113a917678b2", cbc_decrypt(key, ct) == pt)

picture = "......" ".####." "..##.." "..##.." "......"          # as in ecb.py
image = b"".join((b"\x00" if ch == "#" else b"\xff") * 16 for ch in picture)
enc = cbc_encrypt(key, iv, image)
print(len({image[i:i + 16] for i in range(0, 480, 16)}), "distinct pixel blocks ->",
      len({enc[i:i + 16] for i in range(16, 496, 16)}), "distinct ciphertext blocks")
for v in (iv, bytes(range(1, 17))):                       # one message, two IVs
    c = cbc_encrypt(key, v, pt)
    print("IV", v[:3].hex() + "...: c1 starts", c[16:20].hex(), "and c2 starts", c[32:36].hex())
```

```text id="cbc-out"
F.2.1 matches: True True
2 distinct pixel blocks -> 30 distinct ciphertext blocks
IV 000102...: c1 starts 7649abac and c2 starts 5086cb9b
IV 010203...: c1 starts b1791dc5 and c2 starts 93264f1c
```

The program reproduces the CBC example of SP 800-38A and then encrypts the same picture as before. The 2 kinds of pixel block become 30 different ciphertext blocks, one per pixel, and the shape is gone. The last two lines encrypt one two-block message under two IVs, and both ciphertext blocks change. The program uses fixed IVs only so that its output can be printed here; a real implementation draws a fresh random IV for every message.

## Why CBC is CPA-secure {#cbc-security}

> [!THEOREM] CBC is IND-CPA secure
> Let $E$ be a block cipher on $n$-bit blocks, and let CBC use a fresh uniformly random IV for every message. For every adversary $A$ whose encryption queries and challenge total $\sigma$ blocks, there is an adversary $B$ against $E$ as a pseudorandom permutation, running in about the same time, such that
> $$\mathrm{Adv}^{\mathrm{cpa}}_{\mathrm{CBC}}(A) \le \mathrm{Adv}^{\mathrm{prp}}_{E}(B) + \frac{\sigma^2}{2^n}.$$

The bound names the two ways an attacker can win: by telling the block cipher apart from a random permutation, or by waiting for a collision among the inputs to the block cipher, which becomes likely after about $2^{n/2}$ blocks.

> [!PROOF]
> A sketch in three steps.
>
> 1. Replace $E_k$ by a truly random permutation $\pi$. If $A$'s advantage changed noticeably, $A$ could be turned into an adversary $B$ that tells $E_k$ from $\pi$; this costs the term $\mathrm{Adv}^{\mathrm{prp}}_E(B)$.
> 2. With $\pi$ in place, the input to the $i$-th call is $m_i \oplus c_{i-1}$. The IV is uniform, and $\pi$ applied to a new input gives a fresh random output, so as long as no input repeats, every $c_i$ is a random block that carries no information about which message was encrypted. In that case $A$ can only guess.
> 3. Inputs repeat only by chance. Among $\sigma$ uniform $n$-bit values, the probability that some two coincide is at most $\binom{\sigma}{2}/2^n \le \sigma^2/2^n$, the birthday bound. Adding the two terms gives the theorem.

For AES, $n = 128$. After $\sigma = 2^{32}$ blocks, which is 64 GiB, the birthday term is $2^{64}/2^{128} = 2^{-64}$, far too small to matter. For a 64-bit block cipher such as Triple DES, the same $2^{32}$ blocks are only 32 GiB, and $\sigma^2/2^{64} = 1$: the theorem then promises nothing. Repeats really do appear at that scale, and each one leaks something. If $c_i = c_j$, the inputs were equal, so $m_i \oplus m_j = c_{i-1} \oplus c_{j-1}$, and the XOR of two plaintext blocks is exposed. A 64-bit block cipher must therefore change keys long before 32 GiB, while AES's 128-bit block leaves a wide margin.

## A predictable IV breaks CBC {#predictable-iv}

Suppose the attacker can predict the IV of the next message, for example because IVs are a counter or because each message reuses the last ciphertext block of the previous one. Then CBC loses IND-CPA security:

1. The attacker asks for the encryption of any block $x$ and receives $\mathrm{IV}_1$ and $c = E_k(x \oplus \mathrm{IV}_1)$. It now knows $E_k(m^*)$ for $m^* = x \oplus \mathrm{IV}_1$.
2. It predicts the challenge IV, $\mathrm{IV}_p$, and submits $m_0 = \mathrm{IV}_p \oplus m^*$ and any $m_1$ with a different first block.
3. If $m_0$ is encrypted, the first ciphertext block is $E_k(m_0 \oplus \mathrm{IV}_p) = E_k(m^*)$, which the attacker already knows. If $m_1$ is encrypted, it is something else. The attacker wins every time.

The same trick confirms guesses about secret data. If the attacker has seen a victim's block encrypted as $c_s = E_k(s \oplus \mathrm{IV}_s)$ and wonders whether $s$ equals some guess $g$, it gets the block $g \oplus \mathrm{IV}_s \oplus \mathrm{IV}_p$ encrypted under the predicted IV. The cipher's input is then $g \oplus \mathrm{IV}_s$, and the output equals $c_s$ exactly when $g = s$. The program in the box plays this out against a server that chains its IVs, with a secret vote as the victim's block.

<details><summary>Full program: confirming a guess through a predictable IV</summary>

```python title="predictable_iv.py"
# CBC with a predictable IV: confirming a guess about a secret block, for learning only.
from aes128 import encrypt_block, xor

class ChainedCBC:                   # the next IV is the last ciphertext block, as in TLS 1.0
    def __init__(self, key, iv):
        self.key, self.next_iv = key, iv

    def encrypt(self, m):           # one block per message, to keep it short
        iv = self.next_iv
        c = encrypt_block(self.key, xor(m, iv))
        self.next_iv = c
        return iv, c

server = ChainedCBC(b"sixteen byte key", bytes(range(16)))
iv_s, c_s = server.encrypt(b"vote=candidate B")          # the victim's secret block
for guess in (b"vote=candidate A", b"vote=candidate B"):
    predicted = server.next_iv                           # visible on the wire
    _, c = server.encrypt(xor(xor(guess, iv_s), predicted))   # the attacker's chosen block
    print(guess.decode(), "->", "same ciphertext" if c == c_s else "different")
```

```text id="predictable_iv-out"
vote=candidate A -> different
vote=candidate B -> same ciphertext
```

</details>

This is the core of BEAST, the 2011 attack by Duong and Rizzo on TLS 1.0. In that version of TLS, each record was chained to the one before it: its IV was simply the final ciphertext block already sent on the wire, so the attacker knew it in advance. Script running in the victim's browser supplied the chosen plaintext, and by arranging the record boundaries so that a secret cookie fell into a block with only one unknown byte, each guess tested one byte value at a time. TLS 1.1 and 1.2 instead send a fresh random IV with every record.

<Quiz id="q3" />

## Parallelism and errors in CBC {#cbc-properties}

**Speed.** CBC encryption is sequential, because $c_i$ cannot be computed until $c_{i-1}$ is known. Decryption is parallel: $m_i = D_k(c_i) \oplus c_{i-1}$ uses only ciphertext blocks, which the receiver already has, so all the $D_k$ calls can run at once. For the same reason a single block can be decrypted on its own, but changing one plaintext block means re-encrypting every block after it.

**Errors.** Suppose one bit of $c_j$ is flipped in transit. Block $j$ decrypts as $D_k(c_j') \oplus c_{j-1}$, and since a block cipher turns a changed input into an unrelated output, $m_j$ comes out as random-looking garbage. Block $j+1$ decrypts as $D_k(c_{j+1}) \oplus c_j'$; the $D_k$ part is correct, and the flipped bit of $c_j'$ flips exactly the same bit of $m_{j+1}$. Every later block uses only unchanged ciphertext and decrypts correctly. The program in the box flips the lowest bit of $c_2$ in a four-block message and counts the wrong bits in each decrypted block.

<details><summary>Full program: one flipped bit in a CBC ciphertext</summary>

```python title="cbc_errors.py"
# What one flipped ciphertext bit does to CBC decryption, for learning only.
from aes128 import encrypt_block, decrypt_block, xor

key = b"sixteen byte key"
iv = bytes(range(16))               # fixed so the output repeats; a real IV is random
msg = [b"Meet me at noon.", b"Bring the maps. ", b"Come alone, ok? ", b"Burn this note. "]
c = [iv]
for m in msg:                       # encryption is a chain: one block after another
    c.append(encrypt_block(key, xor(m, c[-1])))

c[2] = bytes([c[2][0] ^ 0x01]) + c[2][1:]                  # flip the lowest bit of c2
for i in range(1, 5):               # each block decrypts on its own: c[i-1] and c[i]
    out = xor(decrypt_block(key, c[i]), c[i - 1])
    bits = sum(bin(a ^ b).count("1") for a, b in zip(out, msg[i - 1]))
    text = "".join(chr(x) if 32 <= x < 127 else "?" for x in out)
    print(f"m{i}  bit errors {bits:2}  {text}")
```

</details>

```text id="cbc_errors-out"
m1  bit errors  0  Meet me at noon.
m2  bit errors 62  s??BB??$1??????J
m3  bit errors  1  Bome alone, ok? 
m4  bit errors  0  Burn this note. 
```

Block 2 has 62 of its 128 bits wrong, close to the half that a random block would get, and block 3 has exactly one, which turns "Come" into "Bome". The predictable one-bit change in block 3 is a warning as well as a curiosity. An attacker who wants to change a chosen bit of $m_{j+1}$ can do it by flipping the same bit of $c_j$, paying only with a garbled $m_j$. CBC detects none of this; the [next chapter](/counter-mode-and-malleability) looks at this malleability in detail.

**Deployment.** CBC was for many years the standard way to use a block cipher, in TLS, IPsec, SSH and file encryption. TLS 1.2 still offers CBC cipher suites beside AES-GCM and ChaCha20-Poly1305, but TLS 1.3, published in 2018, removed CBC together with every other mode that lacks authentication. The next two sections explain why.

<Quiz id="q4" />

## The padding oracle attack {#padding-oracle}

In 2002 Serge Vaudenay showed that CBC with PKCS#7 padding falls apart if the receiver reveals whether padding was valid. Picture a server that receives encrypted cookies or tokens, decrypts them with CBC, removes the padding, and responds differently when the padding is wrong: a distinct error code, a different message, or a different response time. Any such signal is a **padding oracle**. The attacker holds an intercepted ciphertext $\mathrm{IV} \| c_1 \| \cdots \| c_t$ and no key, and may send the server as many modified ciphertexts as it likes.

**The last byte.** Take the last two blocks. The plaintext is $m_t = v \oplus c_{t-1}$, where $v = D_k(c_t)$ is unknown. The attacker sends a forged block $X$ followed by $c_t$. The server computes $v \oplus X$ and checks its padding. The attacker sets $X$ to zeros except for its last byte $g$ and tries every value of $g$ from 0 to 255. Exactly one value makes the last byte of $v \oplus X$ equal to `0x01`, which is valid padding:

$$
\begin{aligned}
v_{15} \oplus g &= \texttt{01},\\
v_{15} &= g \oplus \texttt{01},\\
m_{t,15} &= v_{15} \oplus c_{t-1,15},
\end{aligned}
$$

where index 15 is the last byte of a block counted from 0. Rarely, another $g$ is also accepted, because $v \oplus X$ happens to end in `02 02` or a longer valid run. Changing the second-to-last byte of $X$ and asking again tells the two cases apart: only an ending of `01` stays valid.

![Top: an attacker box sends "X followed by c_t" to a server box that decrypts and checks the padding; the server answers valid or invalid. Below, three rows of the last four bytes: v equals D of c_t, all unknown; X, which is 00, 00, 00 and a guess g in the last place; and X XOR v, unknown except that the last byte must be 01 for the answer valid. A note says that the last byte of v is then g XOR 01.](figures/padding-oracle.svg)

*Figure 3. The attacker changes only the last byte of the forged block until the server accepts the padding.*

**The other bytes.** With $v_{15}$ known, the attacker sets the last byte of $X$ to $v_{15} \oplus \texttt{02}$, so that it decrypts to `0x02`, and tries all values of the byte before it until the server accepts the ending `02 02`. That gives $v_{14}$. It then aims for `03 03 03`, and so on, until all 16 bytes of $v$, and so all of $m_t$, are known. To read an earlier block $m_j$, the attacker simply sends forged pairs ending in $c_j$ and uses the real $c_{j-1}$, or the IV for the first block, at the end.

**The cost.** Each byte needs at most 256 guesses, so a block needs at most $256 \times 16 = 4096$ queries and a $t$-block message at most $4096\,t$, plus one confirming query per block. On average about half that is needed. Over a network this takes seconds. The core of the attack fits in a short function:

```python id="recover-block"
def recover_block(prev, block):         # finds v = D_k(block), then m = v xor prev
    v = bytearray(16)
    for pos in range(15, -1, -1):
        p = 16 - pos                    # the padding value this step aims for
        tail = bytes(x ^ p for x in v[pos + 1:])
        for g in range(256):
            fake = bytes(pos) + bytes([g]) + tail
            if oracle(fake, block):
                if pos == 15 and not oracle(fake[:14] + b"\x01" + fake[15:], block):
                    continue            # it was 02 02 or longer, not 01
                v[pos] = g ^ p
                break
    return xor(v, prev)
```

<details><summary>Full program: a toy server and the attack</summary>

```python title="padding_oracle.py"
# A padding oracle attack on CBC against a toy server, for learning only.
from aes128 import encrypt_block, decrypt_block, xor

KEY = b"server's own key"               # known only to the server
queries = 0

def server_encrypt(m, iv=bytes(range(16))):   # CBC with PKCS#7 padding
    p = 16 - len(m) % 16
    m += bytes([p]) * p
    c = [iv]
    for i in range(0, len(m), 16):
        c.append(encrypt_block(KEY, xor(m[i:i + 16], c[-1])))
    return c                            # the list IV, c1, ..., ct

def oracle(prev, block):                # the server says only: padding valid or not
    global queries
    queries += 1
    m = xor(decrypt_block(KEY, block), prev)
    return 1 <= m[-1] <= 16 and m[-m[-1]:] == bytes([m[-1]]) * m[-1]

def recover_block(prev, block):         # finds v = D_k(block), then m = v xor prev
    v = bytearray(16)
    for pos in range(15, -1, -1):
        p = 16 - pos                    # the padding value this step aims for
        tail = bytes(x ^ p for x in v[pos + 1:])
        for g in range(256):
            fake = bytes(pos) + bytes([g]) + tail
            if oracle(fake, block):
                if pos == 15 and not oracle(fake[:14] + b"\x01" + fake[15:], block):
                    continue            # it was 02 02 or longer, not 01
                v[pos] = g ^ p
                break
    return xor(v, prev)

c = server_encrypt(b"user=alice;role=admin")
plain = b"".join(recover_block(c[i - 1], c[i]) for i in range(1, len(c)))
print(plain[:-plain[-1]], "and", plain[-1], "padding bytes")
print(queries, "oracle queries for", len(c) - 1, "blocks")
```

</details>

```text id="padding_oracle-out"
b'user=alice;role=admin' and 11 padding bytes
3335 oracle queries for 2 blocks
```

The toy server holds a 21-byte cookie, which pads to 2 blocks with 11 bytes of `0x0b`. The attacker never sees the key, yet it reads the cookie and its padding with 3335 questions of the form "is this padding valid?", within the worst case of $2 \times 4096 = 8192$.

The attack has worked against real systems many times. In 2010 Rizzo and Duong used a padding oracle in ASP.NET to decrypt cookies and forge authentication tokens. In 2013 AlFardan and Paterson's Lucky Thirteen attack obtained a padding oracle from the timing of TLS implementations up to version 1.2. Several IPsec implementations leaked the same information through their error behaviour.

<Quiz id="q5" />

## Lucky Thirteen and what the oracle really is {#lucky-thirteen}

TLS up to version 1.2 protects CBC records with **MAC-then-pad-then-encrypt**: the sender computes an HMAC over the record, appends it, pads, and encrypts. The receiver must therefore decrypt and remove the padding before it can check the MAC. Early TLS stacks sent different alerts for bad padding and for a bad MAC, which was a padding oracle in plain sight. Once both failures sent the same alert, the remaining difference was time.

When the padding is invalid, an implementation still has to compute a MAC over something, and implementations typically treated the record as unpadded and computed the MAC over a slightly longer string. AlFardan and Paterson showed that this could cost one extra block of the hash's compression function, a difference of about a microsecond. Each wrong guess ends the TLS session, so the attack needed about $2^{23}$ sessions to recover one byte, which a script in the victim's browser can make by reconnecting again and again. The name comes from the 13 bytes of record header that TLS includes in the MAC, a length that happens to line up the hash blocks in the attacker's favour. The lesson for implementers was that a truly constant-time padding check is hard to write, and several rounds of fixes followed.

The deeper lesson is about design. A padding oracle comes from processing ciphertext that nobody has authenticated, and CBC happens to be the mode in which it was found. CBC will decrypt any ciphertext an attacker invents, and the server then runs its padding check on attacker-chosen data. With **Encrypt-then-MAC**, the receiver verifies a MAC over the ciphertext first and rejects every forged ciphertext before decrypting it, so the padding check never runs on anything the attacker made. AEAD modes have the same property built in. That is why TLS 1.3 kept only AEAD modes and dropped CBC entirely.

<Quiz id="q6" />

## OFB and CFB {#ofb-cfb}

The other two modes of FIPS 81 use the block cipher to make a keystream and XOR it with the message, like a stream cipher.

> [!DEFINITION] OFB and CFB
> **Output feedback (OFB):** $s_0 = \mathrm{IV}$, $s_i = E_k(s_{i-1})$, and $c_i = m_i \oplus s_i$; decryption is $m_i = c_i \oplus s_i$.
>
> **Cipher feedback (CFB):** $c_0 = \mathrm{IV}$, $c_i = m_i \oplus E_k(c_{i-1})$; decryption is $m_i = c_i \oplus E_k(c_{i-1})$.

![Two diagrams of three columns. Top, OFB: the IV enters the first E_k box; each E_k output goes right into the next E_k box and down into an XOR with m1, m2 or m3, giving c1, c2 and c3. Bottom, CFB: the IV enters the first E_k box, whose output is XORed with m1 to give c1; c1 is carried right into the second E_k box, whose output is XORed with m2 to give c2, which feeds the third box in the same way.](figures/ofb-cfb.svg)

*Figure 4. OFB feeds each cipher output into the next call; CFB feeds each ciphertext block into the next call.*

In OFB the keystream $s_1, s_2, \dots$ is fixed as soon as the key and IV are chosen. It can be computed before the message exists, and encryption and decryption are the same operation. That independence is also its weak spot: two messages encrypted under the same key and IV share a keystream, and the XOR of their ciphertexts is the XOR of their plaintexts. An OFB IV must therefore never repeat under one key, and a CFB IV, like a CBC IV, must be unpredictable.

The two modes react differently to damage in transit. A flipped ciphertext bit in OFB flips exactly one plaintext bit and nothing else. But if a whole ciphertext block is lost, every later block is decrypted with the wrong keystream block and the rest of the message is ruined, because OFB has no way to resynchronise. CFB is **self-synchronising**. Each keystream block depends only on the previous ciphertext block, so after a lost or corrupted block the receiver produces one more bad block and then recovers.

Both modes use only the forward direction $E_k$, for encryption and for decryption, and never $D_k$; CTR shares this property. In hardware this means building only the encryption circuit, which for AES saves the inverse S-box and InvMixColumns. The program in the box checks both modes against SP 800-38A using only `encrypt_block`, then loses block 2 of a four-block message in transit.

<details><summary>Full program: OFB and CFB with only the forward cipher</summary>

```python title="ofb_cfb.py"
# OFB and CFB over AES-128, using only the forward cipher, for learning only.
from aes128 import encrypt_block, xor

def ofb(key, iv, data, decrypt=False):   # encrypting and decrypting are the same
    out, s = b"", iv
    for i in range(0, len(data), 16):
        s = encrypt_block(key, s)   # key and IV alone fix the keystream
        out += xor(data[i:i + 16], s)
    return out

def cfb(key, iv, data, decrypt=False):
    out, prev = b"", iv
    for i in range(0, len(data), 16):
        block = xor(data[i:i + 16], encrypt_block(key, prev))
        prev = data[i:i + 16] if decrypt else block   # feed back the ciphertext block
        out += block
    return out

key, iv = bytes.fromhex("2b7e151628aed2a6abf7158809cf4f3c"), bytes(range(16))   # SP 800-38A
pt = bytes.fromhex("6bc1bee22e409f96e93d7e117393172aae2d8a571e03ac9c9eb76fac45af8e51")
o, f, first = ofb(key, iv, pt), cfb(key, iv, pt), "3b3fd92eb72dad20333449f8e83cfb4a"
print("OFB F.4.1:", o.hex() == first + "7789508d16918f03f53c52dac54ed825", ofb(key, iv, o) == pt)
print("CFB F.3.13:", f.hex() == first + "c8a64537a0b3a93fcde3cdad9f1ce58b", cfb(key, iv, f, True) == pt)

msg = b"Block 1 is fine.Block 2 is lost.Block 3 arrives.Block 4 arrives."
for name, mode in (("OFB", ofb), ("CFB", cfb)):
    c = mode(key, iv, msg)
    got = mode(key, iv, c[:16] + c[32:], decrypt=True)    # block 2 is lost in transit
    print(name, "".join(chr(x) if 32 <= x < 127 else "?" for x in got))
```

</details>

```text id="ofb_cfb-out"
OFB F.4.1: True True
CFB F.3.13: True True
OFB Block 1 is fine.<@??\??X?Fy????y#77V}5`??C?zi?UC
CFB Block 1 is fine.&`?X3??;?{s?S???Block 4 arrives.
```

After the gap, OFB never recovers. CFB loses block 3 as well, because block 3 was decrypted with feedback from the wrong block, and then decrypts block 4 correctly.

Neither mode is much used today. OFB is sequential in both directions; CFB encrypts sequentially and decrypts in parallel. Neither provides integrity: flipping a ciphertext bit flips the same plaintext bit, exactly as in a stream cipher. CTR mode keeps their advantages, needing no padding and only the forward cipher, and adds full parallelism and random access, so it has largely replaced both.

<Quiz id="q7" />

## The modes side by side {#comparison}

The table collects the properties of the four classical modes and of CTR, which the next chapter develops. "Read only" random access means one block can be decrypted alone, but changing one block forces re-encryption of everything after it.

| Mode | IND-CPA | Padding | Parallel encryption | Parallel decryption | Random access |
|---|---|---|---|---|---|
| ECB | no | needed | yes | yes | yes |
| CBC | yes | needed | no | yes | read only |
| OFB | yes | none | no | no | no |
| CFB | yes | none | no | yes | read only |
| CTR | yes | none | yes | yes | yes |

The history of modes is a chain of failures, each answered by the next design.

| Year | Event |
|---|---|
| 1980 | FIPS 81 standardises ECB, CBC, OFB and CFB for DES |
| 2000 | Lipmaa, Rogaway and Wagner recommend CTR mode to NIST |
| 2001 | NIST SP 800-38A adds CTR |
| 2002 | Vaudenay publishes the padding oracle attack |
| 2004 | McGrew and Viega propose GCM |
| 2005 | Bernstein publishes Poly1305-AES |
| 2006 | Rogaway and Shrimpton propose SIV |
| 2007 | NIST SP 800-38D standardises GCM |
| 2008 | Bernstein publishes ChaCha20 |
| 2013 | Lucky Thirteen |
| 2015 | RFC 7539 specifies ChaCha20-Poly1305 |
| 2018 | RFC 8446, TLS 1.3, allows only AEAD |
| 2019 | RFC 8452 specifies AES-GCM-SIV |

The ECB penguin pushed designers to CBC. BEAST and the padding oracles pushed them toward CTR, which has no padding and no chained IV. The lack of integrity in every one of these modes led to authenticated encryption, and the damage done by a repeated nonce in GCM led to nonce-misuse-resistant schemes such as SIV.

## A last exercise {#last-exercise}

An attacker runs the padding oracle attack on block $c_j$ of a long ciphertext, sending forged pairs $X \| c_j$. The guess $g = $ `0x3a` in the last byte of $X$ is accepted, and the confirming query is accepted too. The real previous block $c_{j-1}$ ends in the byte `0x5c`. What is the last plaintext byte of $m_j$, and what value does the attacker put in the last byte of $X$ when it starts working on the second-to-last byte?

> [!SOLUTION] Show solution
> 1. A valid answer that survives the confirming query means $v_{15} \oplus g = $ `0x01`, so $v_{15} = $ `0x3a` $\oplus$ `0x01` $=$ `0x3b`.
> 2. The plaintext byte is $m_{j,15} = v_{15} \oplus c_{j-1,15} = $ `0x3b` $\oplus$ `0x5c` $=$ `0x67`, which is the letter g in ASCII.
> 3. For the next byte the target ending is `02 02`, so the last byte of $X$ must decrypt to `0x02`: it is $v_{15} \oplus$ `0x02` $=$ `0x39`. The attacker then tries all 256 values of the byte before it.

The [next chapter](/counter-mode-and-malleability) turns to counter mode, the parallel keystream mode that the table above already favours, and to the reason that none of these modes is enough on its own.

## Sources {#sources}

- NIST, FIPS 81, *DES Modes of Operation*, 1980.
- M. Dworkin, NIST SP 800-38A, *Recommendation for Block Cipher Modes of Operation: Methods and Techniques*, 2001.
- R. Housley, RFC 5652, *Cryptographic Message Syntax*, 2009, section 6.3 (the padding called PKCS#7 here).
- M. Bellare, A. Desai, E. Jokipii and P. Rogaway, "A Concrete Security Treatment of Symmetric Encryption", FOCS 1997 (the CBC bound).
- S. Vaudenay, "Security Flaws Induced by CBC Padding", EUROCRYPT 2002.
- T. Duong and J. Rizzo, "Here Come The XOR Ninjas", Ekoparty 2011 (BEAST).
- T. Duong and J. Rizzo, "Cryptography in the Web: The Case of Cryptographic Design Flaws in ASP.NET", IEEE S&P 2011.
- N. J. AlFardan and K. G. Paterson, "Lucky Thirteen: Breaking the TLS and DTLS Record Protocols", IEEE S&P 2013.
- P. Ducklin, "Anatomy of a password disaster: Adobe's giant-sized cryptographic blunder", Naked Security, 2013.
- E. Rescorla, RFC 8446, the specification of TLS 1.3, 2018.
