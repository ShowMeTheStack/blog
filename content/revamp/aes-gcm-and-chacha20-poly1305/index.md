---
title: "AES-GCM and ChaCha20-Poly1305: The Two Standard AEADs"
slug: "aes-gcm-and-chacha20-poly1305"
date: "2026-12-24"
updated: "2026-12-24"
description: "How AES-GCM computes its tag with GHASH over GF(2^128) and ChaCha20-Poly1305 with Poly1305 modulo 2^130 - 5, what associated data protects, how long a key and a tag last, why a repeated nonce ruins GCM, and when to choose each."
tags: [cryptography, aead, aes-gcm, ghash, chacha20-poly1305, poly1305, xchacha20, nonce-reuse]
series: "cryptography"
series_order: 23
teaches: [aes-gcm, ghash, gcm-associated-data, gcm-security-bounds, gcm-tag-truncation, gcm-nonce-reuse, poly1305, chacha20-poly1305, xchacha20, aead-choice]
mentions: [counter-mode, chacha20, finite-fields, carter-wegman-mac, encrypt-then-mac, carry-less-multiplication, cache-timing-attack, int-ctxt, tls-1-3]
prerequisites: [finite-fields, chacha20, aes-rijndael, indistinguishability-and-unforgeability, counter-mode-and-malleability]
merged_from: []
---

The [previous chapter](/counter-mode-and-malleability) ended with a problem: counter mode hides a plaintext but lets an attacker flip any bit of it, so a ciphertext needs a tag that the receiver checks before trusting anything. An **authenticated encryption scheme with associated data** (AEAD) does both jobs at once. It takes a key, a nonce, a plaintext and some associated data, and returns a ciphertext and a tag. Decryption either returns the plaintext or rejects.

Two AEADs carry most of today's encrypted traffic. AES-GCM runs counter mode on AES and computes its tag with a polynomial over the field $GF(2^{128})$. ChaCha20-Poly1305 runs the [ChaCha20](/chacha20) stream cipher and computes its tag with a polynomial modulo the prime $2^{130} - 5$. The two follow the same plan, so the chapter takes GCM apart first and then shows what ChaCha20-Poly1305 changes. The Python programs are small models written for learning and checked against published test vectors; real systems should use a vetted cryptographic library.

## GHASH: a polynomial evaluated at a secret point {#ghash}

A tag has to depend on every bit of the ciphertext and the associated data, and it has to be cheap to compute on gigabytes. GCM's answer is to treat the data as the coefficients of a polynomial and evaluate that polynomial at a secret point $H$.

The arithmetic happens in the binary field from the [finite fields chapter](/finite-fields#binary-fields). A 128-bit block is a polynomial of degree below 128 with coefficients 0 or 1. Adding two blocks is XOR. Multiplying them is polynomial multiplication without carries, followed by reduction modulo

$$
p(x) = x^{128} + x^7 + x^2 + x + 1 .
$$

This polynomial has only 5 nonzero terms, so reduction is cheap: every bit that lands above $x^{127}$ is folded back with $x^{128} = x^7 + x^2 + x + 1$, which costs four XORs. "Without carries" is easiest to see on small numbers. As polynomials, $0111$ times $0011$ is $(x^2 + x + 1)(x + 1) = x^3 + 1$, because the middle terms appear twice and cancel. The carry-less product is $1001$, which is 9, while the integer product $7 \times 3$ is 21.

> [!DEFINITION] GHASH
> For a hash key $H$ and blocks $X_1, \dots, X_s$,
> $$
> \begin{aligned}
> \mathrm{GHASH}_H&(X_1, \dots, X_s)\\
> &= X_1 H^s \oplus X_2 H^{s-1}\\
> &\quad \oplus \cdots \oplus X_s H .
> \end{aligned}
> $$
> It is computed by Horner's rule: $Y_0 = 0$, $Y_i = (Y_{i-1} \oplus X_i) \cdot H$, and the output is $Y_s$.

Horner's rule costs one field multiplication per block, and the blocks can stream in one at a time. The same rule in ordinary arithmetic evaluates $3 \cdot 10^3 + 1 \cdot 10^2 + 4 \cdot 10$ from the digits 3, 1, 4 and the point 10: $Y_1 = 30$, $Y_2 = (30 + 1) \cdot 10 = 310$, $Y_3 = (310 + 4) \cdot 10 = 3140$. For two blocks of GHASH it reads $Y_1 = X_1 H$ and

$$
Y_2 = (X_1 H \oplus X_2) H = X_1 H^2 \oplus X_2 H .
$$

The property that makes GHASH useful for a tag is that two different inputs rarely produce outputs that differ by a chosen amount.

> [!THEOREM] GHASH is almost XOR-universal
> Let $X \ne X'$ be two inputs whose difference polynomial is not identically zero, each at most $\ell$ blocks long, and write $G_H$ for $\mathrm{GHASH}_H$. For every 128-bit $\delta$, over a uniformly random $H$,
> $$
> \begin{aligned}
> \Pr_H\bigl[\,&G_H(X) \oplus G_H(X') = \delta\,\bigr]\\
> &\le \frac{\ell}{2^{128}} .
> \end{aligned}
> $$

The proof is one line of algebra. $\mathrm{GHASH}_H(X) \oplus \mathrm{GHASH}_H(X') \oplus \delta$ is a nonzero polynomial in $H$ of degree at most $\ell$, and a polynomial that is not identically zero vanishes at no more points of a field than its degree. Only those values of $H$ satisfy the equation, out of $2^{128}$. The condition on the difference matters: prepending a zero block to $X$ changes the input without changing GHASH. GCM rules this out by ending every input with a block that holds the lengths, so two different GCM inputs always differ in some coefficient.

**Three ways to multiply.** The program below multiplies bit by bit: 128 steps of a conditional XOR and a shift. Written without branches on secret bits it runs in constant time, but it is slow. Fast software precomputes tables of multiples of $H$ and looks them up, which leaks $H$ through cache timing, the same weakness as [table-based AES](/attacks-on-block-ciphers#side-channels). Modern processors have a carry-less multiply instruction (PCLMULQDQ on x86) that multiplies two 64-bit polynomials. Three of them build the 128-bit product, shifts and XORs reduce it, and GHASH runs at about one block per cycle in constant time.

> [!DEEPER] Going deeper: three multiplications instead of four
> Split $a = a_1 x^{64} + a_0$ and $b = b_1 x^{64} + b_0$ into 64-bit halves. Schoolbook multiplication needs the four products $a_1 b_1$, $a_1 b_0$, $a_0 b_1$, $a_0 b_0$. Karatsuba's trick computes only three, because over $GF(2)$
> $$
> \begin{aligned}
> a_1 b_0 \oplus a_0 b_1 = {}& (a_1 \oplus a_0)(b_1 \oplus b_0)\\
> &\oplus a_1 b_1 \oplus a_0 b_0 .
> \end{aligned}
> $$
> The 255-bit result is then reduced with $x^{128} = x^7 + x^2 + x + 1$, applied twice. How these instructions sit in a processor is covered in [the hardware view of Carter-Wegman MACs](/hashes-macs-and-lightweight-aead#carter-wegman).

## GCM encryption and decryption {#gcm}

David McGrew and John Viega published the Galois/Counter Mode in 2004, and NIST adopted it as SP 800-38D in 2007. It is the most widely deployed AEAD: TLS 1.3, IPsec and SSH all use it. With key $k$, a 96-bit nonce $N$, associated data $A$ and plaintext blocks $m_1, \dots, m_n$ (the last may be short), encryption runs five steps.

1. Compute the hash key $H = E_k(0^{128})$, the encryption of the all-zero block.
2. Form the starting counter block $J_0 = N \,\|\, 0^{31} \,\|\, 1$.
3. Encrypt in counter mode from the next counter: $c_i = m_i \oplus E_k(J_0 + i)$, where $+\,i$ adds to the last 32 bits. The last keystream block is cut to the length of $m_n$.
4. Build the hash input $S = A \,\|\, 0^* \,\|\, C \,\|\, 0^* \,\|\, \mathrm{len}(A) \,\|\, \mathrm{len}(C)$: the associated data and the ciphertext, each padded with zeros to whole blocks, then one block holding both lengths in bits, 64 bits each.
5. Compute the tag $T = \mathrm{GHASH}_H(S) \oplus E_k(J_0)$ and send $(N, C, T)$.

![Top row: three counter blocks J0, J0 + 1 and J0 + 2 each go into an AES box. The outputs for J0 + 1 and J0 + 2 are XORed with the plaintext blocks m1 and m2 to give the ciphertext blocks c1 and c2; the output for J0 runs down the left side as the mask. Bottom: GHASH as a chain of multiply-by-H boxes. A1 enters first, then c1, c2 and the length block L are XORed into the running value before each further multiplication. The result Y4 is XORed with the mask to give the tag T. A note says H is AES of the zero block.](figures/gcm.svg)

*Figure 1. AES-GCM on one block of associated data and two blocks of plaintext.*

Figure 1 traces the smallest interesting case: one block of associated data $A_1$, two plaintext blocks and the length block $L$. GHASH runs over four blocks,

$$
\begin{aligned}
Y_1 &= A_1 H, & Y_2 &= (Y_1 \oplus c_1) H,\\
Y_3 &= (Y_2 \oplus c_2) H, & Y_4 &= (Y_3 \oplus L) H,
\end{aligned}
$$

and the tag is $T = Y_4 \oplus E_k(J_0)$. The message costs 4 AES calls (on $0^{128}$, $J_0$, $J_0 + 1$ and $J_0 + 2$) and 4 field multiplications. Since $H$ is the same for every message under the key, an implementation computes it once.

**Why the mask $E_k(J_0)$.** GHASH by itself is a public polynomial in a fixed $H$. If the tag were just $\mathrm{GHASH}_H(S)$, one message with a known tag would give the attacker an equation in the single unknown $H$, whose roots they could find. Adding $E_k(J_0)$, a fresh pseudorandom block for every nonce, hides the GHASH output the way a one-time pad hides a message. A polynomial hash followed by a one-time pad is a one-time MAC in the Carter-Wegman style, and each nonce supplies a new pad.

**Decryption.** The receiver recomputes $H$, $J_0$, $S$ and the tag from the received $A$ and $C$, and compares it with $T$ in constant time. On a mismatch it returns the rejection symbol $\bot$ and nothing else. Only if the tags agree does it run counter mode to recover the plaintext. The tag covers the ciphertext, so GCM is encrypt-then-MAC packed into one algorithm. Two special cases follow from the steps: with no associated data, $S$ starts directly with the ciphertext, and with no plaintext GCM only authenticates $A$, a mode NIST calls **GMAC**.

```python id="gcm-core"
def ghash(h, xs):                        # Horner's rule: Y_i = (Y_(i-1) xor X_i) * H
    y = 0
    for x in xs:
        y = gf_mul(y ^ x, h)
    return y


def gcm_tag(rk, j0, ad, ct):
    h = aes128(rk, 0)                    # hash key H = E_k(0^128)
    lengths = (8 * len(ad)) << 64 | 8 * len(ct)
    return ghash(h, blocks(ad) + blocks(ct) + [lengths]) ^ aes128(rk, j0)


def gcm_encrypt(key, nonce, pt, ad=b""):
    rk, j0 = expand_key(key), int.from_bytes(nonce, "big") << 32 | 1     # J0 = N || 0^31 || 1
    ct = keystream_xor(rk, j0, pt)
    return ct, gcm_tag(rk, j0, ad, ct).to_bytes(16, "big")


def gcm_decrypt(key, nonce, ct, tag, ad=b""):
    rk, j0 = expand_key(key), int.from_bytes(nonce, "big") << 32 | 1
    good = gcm_tag(rk, j0, ad, ct).to_bytes(16, "big")
    if not hmac.compare_digest(good, tag):      # check the tag first, in constant time
        return None                             # reject: no plaintext is released
    return keystream_xor(rk, j0, ct)
```

<details><summary>Full program: AES-128 and GCM, with the specification's test cases</summary>

```python title="aesgcm.py"
# AES-128-GCM written from NIST SP 800-38D and FIPS 197, for learning only.
# Real systems use a vetted cryptographic library.
import hmac

M32 = (1 << 32) - 1


# ---------------------------------------------------------------- AES-128 (FIPS 197), one block at a time
def xtime(a):
    return ((a << 1) ^ 0x1B) & 0xFF if a & 0x80 else a << 1


def mul8(a, b):                          # product in GF(2^8) modulo x^8 + x^4 + x^3 + x + 1
    r = 0
    while b:
        if b & 1:
            r ^= a
        a, b = xtime(a), b >> 1
    return r


def sbox_entry(x):                       # inverse (0 maps to 0), then the affine map
    inv = next((y for y in range(1, 256) if mul8(x, y) == 1), 0)
    rot = lambda v, k: ((v << k) | (v >> (8 - k))) & 0xFF
    return inv ^ rot(inv, 1) ^ rot(inv, 2) ^ rot(inv, 3) ^ rot(inv, 4) ^ 0x63


SBOX = [sbox_entry(x) for x in range(256)]


def expand_key(key):                     # 11 round keys of 16 bytes
    w = [list(key[i:i + 4]) for i in range(0, 16, 4)]
    rcon = 1
    for i in range(4, 44):
        t = list(w[i - 1])
        if i % 4 == 0:
            t = [SBOX[b] for b in t[1:] + t[:1]]
            t[0] ^= rcon
            rcon = xtime(rcon)
        w.append([a ^ b for a, b in zip(w[i - 4], t)])
    return [sum(w[4 * r:4 * r + 4], []) for r in range(11)]


def aes128(rk, block):                   # block and result are 128-bit integers
    s = [a ^ b for a, b in zip(block.to_bytes(16, "big"), rk[0])]
    for r in range(1, 11):
        s = [SBOX[b] for b in s]
        s = [s[(i + 4 * (i % 4)) % 16] for i in range(16)]          # ShiftRows
        if r < 10:
            out = []
            for c in range(4):                                     # MixColumns
                a = s[4 * c:4 * c + 4]
                out += [mul8(a[i], 2) ^ mul8(a[(i + 1) % 4], 3) ^ a[(i + 2) % 4] ^ a[(i + 3) % 4] for i in range(4)]
            s = out
        s = [a ^ b for a, b in zip(s, rk[r])]
    return int.from_bytes(bytes(s), "big")


# ---------------------------------------------------------------- GF(2^128) in GCM's bit order
R = 0xE1 << 120                          # x^128 = x^7 + x^2 + x + 1, written with bit 0 on the left


def gf_mul(x, y):
    z = 0
    for i in range(127, -1, -1):         # bits of y from the left (the x^0 coefficient) to the right
        if (y >> i) & 1:
            z ^= x
        x = (x >> 1) ^ R if x & 1 else x >> 1      # x times the field element "x"
    return z


def gf_pow(a, e):                        # square and multiply; the unit element is the top bit
    r = 1 << 127
    while e:
        if e & 1:
            r = gf_mul(r, a)
        a, e = gf_mul(a, a), e >> 1
    return r


def blocks(data):                        # 16-byte blocks as integers, the last one padded with zeros
    return [int.from_bytes(data[i:i + 16].ljust(16, b"\0"), "big") for i in range(0, len(data), 16)]


def keystream_xor(rk, j0, data):         # counter mode from J0 + 1, incrementing the low 32 bits
    out = bytearray()
    for i in range(0, len(data), 16):
        ctr = (j0 & ~M32) | ((j0 + 1 + i // 16) & M32)
        pad = aes128(rk, ctr).to_bytes(16, "big")
        out += bytes(a ^ b for a, b in zip(data[i:i + 16], pad))
    return bytes(out)


def ghash(h, xs):                        # Horner's rule: Y_i = (Y_(i-1) xor X_i) * H
    y = 0
    for x in xs:
        y = gf_mul(y ^ x, h)
    return y


def gcm_tag(rk, j0, ad, ct):
    h = aes128(rk, 0)                    # hash key H = E_k(0^128)
    lengths = (8 * len(ad)) << 64 | 8 * len(ct)
    return ghash(h, blocks(ad) + blocks(ct) + [lengths]) ^ aes128(rk, j0)


def gcm_encrypt(key, nonce, pt, ad=b""):
    rk, j0 = expand_key(key), int.from_bytes(nonce, "big") << 32 | 1     # J0 = N || 0^31 || 1
    ct = keystream_xor(rk, j0, pt)
    return ct, gcm_tag(rk, j0, ad, ct).to_bytes(16, "big")


def gcm_decrypt(key, nonce, ct, tag, ad=b""):
    rk, j0 = expand_key(key), int.from_bytes(nonce, "big") << 32 | 1
    good = gcm_tag(rk, j0, ad, ct).to_bytes(16, "big")
    if not hmac.compare_digest(good, tag):      # check the tag first, in constant time
        return None                             # reject: no plaintext is released
    return keystream_xor(rk, j0, ct)


if __name__ == "__main__":
    fips = aes128(expand_key(bytes(range(16))), int("00112233445566778899aabbccddeeff", 16))
    print("AES-128 FIPS 197 example:", "OK" if f"{fips:032x}" == "69c4e0d86a7b0430d8cdb78070b4c55a" else "FAIL")
    K3, N3 = bytes.fromhex("feffe9928665731c6d6a8f9467308308"), bytes.fromhex("cafebabefacedbaddecaf888")
    P3 = bytes.fromhex("d9313225f88406e5a55909c5aff5269a86a7a9531534f7da2e4c303d8a318a72"
                       "1c3c0c95956809532fcf0e2449a6b525b16aedf5aa0de657ba637b391aafd255")
    C3 = bytes.fromhex("42831ec2217774244b7221b784d0d49ce3aa212f2c02a4e035c17e2329aca12e"
                       "21d514b25466931c7d8f6a5aac84aa051ba30b396a0aac973d58e091473f5985")
    A4 = bytes.fromhex("feedfacedeadbeeffeedfacedeadbeefabaddad2")
    cases = [  # (name, key, nonce, plaintext, ad, ciphertext, tag) from the GCM specification
        ("1 (empty)", bytes(16), bytes(12), b"", b"", b"", "58e2fccefa7e3061367f1d57a4e7455a"),
        ("2 (one zero block)", bytes(16), bytes(12), bytes(16), b"",
         bytes.fromhex("0388dace60b6a392f328c2b971b2fe78"), "ab6e47d42cec13bdf53a67b21257bddf"),
        ("3 (64 bytes)", K3, N3, P3, b"", C3, "4d5c2af327cd64a62cf35abd2ba6fab4"),
        ("4 (60 bytes, 20 bytes AD)", K3, N3, P3[:60], A4, C3[:60], "5bc94fbc3221a5db94fae95ae7121a47"),
    ]
    for name, k, n, p, a, c, t in cases:
        ct, tag = gcm_encrypt(k, n, p, a)
        ok = ct == c and tag.hex() == t and gcm_decrypt(k, n, ct, tag, a) == p
        print(f"GCM test case {name}:", "OK" if ok else "FAIL", "tag", tag.hex()[:8] + "...")
    ct, tag = gcm_encrypt(K3, N3, P3[:60], A4)
    flipped = bytes([ct[0] ^ 1]) + ct[1:]
    print("one ciphertext bit flipped:", gcm_decrypt(K3, N3, flipped, tag, A4))
```

</details>

The full program builds AES-128 from the standard, checks it on the example printed in FIPS 197, and then runs four test cases from the GCM specification: an empty message, one zero block, a 64-byte message, and a 60-byte message with 20 bytes of associated data. The last line flips one ciphertext bit and asks for a decryption.

```text id="gcm-out"
AES-128 FIPS 197 example: OK
GCM test case 1 (empty): OK tag 58e2fcce...
GCM test case 2 (one zero block): OK tag ab6e47d4...
GCM test case 3 (64 bytes): OK tag 4d5c2af3...
GCM test case 4 (60 bytes, 20 bytes AD): OK tag 5bc94fbc...
one ciphertext bit flipped: None
```

Rejection must be all or nothing. A decryptor that streams plaintext out before the tag has been checked hands the attacker the malleable counter mode of the previous chapter, because the bits they flipped have already been acted on by the time the tag fails. Verification and release happen as one step.

<Quiz id="q1" />

<Quiz id="q2" />

## Associated data {#associated-data}

Some bytes of a message cannot be encrypted, because something along the way has to read them, yet they must not be changed. Associated data is that part: it travels in the clear and is covered by the tag. Typical uses are these.

- **TLS 1.3** uses each record's header (content type, legacy version and length) as associated data.
- **IPsec ESP** authenticates the security parameter index, which names the key, and the sequence number.
- **Database encryption** can use a row's primary key as associated data. The encrypted cell is then bound to its row, and a cell copied into another row fails to decrypt.
- **Key wrapping** binds metadata, such as what a key may be used for, to the encrypted key.

The program below protects one TLS-style record. The 5-byte header holds the type 23 (application data), the version 3.3 that TLS 1.3 keeps for compatibility, and the length 29 of what follows: 13 bytes of encrypted data and a 16-byte tag. The nonce is the record number XORed into a fixed IV, as TLS 1.3 does, so it never repeats under a key.

```python title="tls_record.py"
# A TLS 1.3-style record protected by AES-128-GCM. The 5-byte header is associated data:
# it travels in the clear but is covered by the tag. For learning only.
from aesgcm import gcm_encrypt, gcm_decrypt

key, iv = bytes(range(16)), bytes.fromhex("a0a1a2a3a4a5a6a7a8a9aaab")


def nonce(seq):                          # TLS 1.3: the record number XORed into the fixed IV
    return bytes(a ^ b for a, b in zip(iv, seq.to_bytes(12, "big")))


inner = b"GET /balance" + bytes([23])    # the data, then its real content type
header = bytes([23, 3, 3]) + (len(inner) + 16).to_bytes(2, "big")
ct, tag = gcm_encrypt(key, nonce(0), inner, header)
print("header", header.hex(), "| record", len(header + ct + tag), "bytes")
print("record 0 as sent:     ", gcm_decrypt(key, nonce(0), ct, tag, header))
edited = bytes([22]) + header[1:]        # claim the record is a handshake message
print("header type edited:   ", gcm_decrypt(key, nonce(0), ct, tag, edited))
print("replayed as record 1: ", gcm_decrypt(key, nonce(1), ct, tag, header))
```

```text id="tls-out"
header 170303001d | record 34 bytes
record 0 as sent:      b'GET /balance\x17'
header type edited:    None
replayed as record 1:  None
```

Changing one header byte makes the tag fail, and so does replaying the record in another position, because the receiver computes a different nonce for record 1.

**Binding context.** The question to ask about any ciphertext is what surrounding information would change its meaning, and the answer belongs in the associated data: the sender, the recipient, a timestamp, a sequence number, the channel or conversation. Consider a group chat whose members share one key, where the header "from Alice, to Bob" is sent in the clear but left out of the associated data. An attacker who rewrites the header to "to Carol" produces a message that still verifies, and Carol's client shows Alice's words as addressed to her. Putting the header into the associated data turns that cut-and-paste attack into a rejected message.

## How much a GCM key can protect {#gcm-bounds}

GCM comes with a proof: if AES behaves like a random permutation, GCM is a secure AEAD in the sense of the [indistinguishability and unforgeability](/indistinguishability-and-unforgeability) chapter. The bounds count $\sigma$, the total number of blocks encrypted under one key, $q$ encryptions, $q_d$ forgery attempts, and $L_{\max}$, the length in blocks of the longest hash input.

> [!THEOREM] Security of GCM (McGrew and Viega)
> $$
> \begin{aligned}
> \mathrm{Adv}^{\text{IND-CPA}} &\le \mathrm{Adv}^{\text{PRP}}\\
> &\quad + \frac{\sigma^2}{2^{128}},\\
> \mathrm{Adv}^{\text{INT-CTXT}} &\le \mathrm{Adv}^{\text{PRP}}\\
> &\quad + \frac{(q + q_d + 1)^2}{2^{128}}\\
> &\quad + \frac{q_d L_{\max}}{2^{128}} .
> \end{aligned}
> $$

The first term in each line is the chance of telling AES apart from a random permutation. The squared terms come from the birthday bound: a random permutation never repeats an output, a random function eventually does, and the proof pays for the difference. The last term is the forgery itself.

> [!PROOF]
> Replace AES by a random function. Then each $E_k(J_0)$ is an independent uniform block, and every tag the attacker has seen tells them nothing about $H$. A forgery attempt submits a hash input $S^*$ with tag $T^*$. If its nonce is new, its mask is a fresh uniform block and $T^*$ is right with probability $2^{-128}$. If its nonce was used for an earlier $S_i$, then $S^* \ne S_i$ and success needs $\mathrm{GHASH}_H(S^*) \oplus \mathrm{GHASH}_H(S_i) = T^* \oplus T_i$, a nonzero polynomial in $H$ of degree at most $L_{\max}$. By the [GHASH theorem](#ghash) this happens for at most $L_{\max}$ of the $2^{128}$ keys. Adding over $q_d$ attempts gives the last term.

**What the bounds allow.** For AES-128-GCM with a 128-bit tag, confidentiality holds while the data under one key stays well below $2^{64}$ blocks, which is $2^{68}$ bytes, or 256 exbibytes. Each forgery attempt succeeds with probability at most $L_{\max}/2^{128}$. The tighter limit in practice is the nonce. With random 96-bit nonces, $q$ messages repeat a nonce with probability about $q^2/2^{97}$. At $q = 2^{32}$ that is $2^{-33}$, just below the target of $2^{-32}$, so NIST caps random-nonce use at $2^{32}$ messages per key, after which the key must be replaced.

**Shorter tags.** SP 800-38D allows tags of 128, 120, 112, 104 and 96 bits, and 64 or 32 bits for special applications. A $t$-bit tag is guessed with probability $2^{-t}$ per attempt at best, and NIST recommends at least 96 bits in general and 128 bits where security matters most. The difference is large when the attacker can try quickly. Against 32-bit tags at $10^6$ attempts per second, each second succeeds with probability about $10^6/2^{32} \approx 0.023\%$, and an hour of trying succeeds with probability

$$
1 - (1 - 2^{-32})^{3.6 \times 10^{9}} \approx 57\% .
$$

A 128-bit tag at the same rate needs about $2^{128}/10^6 \approx 3 \times 10^{32}$ seconds. Truncated GHASH tags are in fact weaker than $2^{-t}$ suggests, because the linear structure of GHASH helps a forger keep many tag bits fixed; [the hardware chapter on tag length](/hashes-macs-and-lightweight-aead#tag-truncation) shows how.

**Many keys.** A large service may run $t$ keys at once, each encrypting $q$ messages with random nonces. The chance that some key repeats a nonce is at most about $t\,q^2/2^{96}$. With $t = 2^{20}$ keys and $q = 2^{32}$ messages each,

$$
\frac{2^{20} \cdot 2^{64}}{2^{96}} = 2^{-12},
$$

one chance in 4096 that somewhere in the fleet a nonce repeats. This is why large deployments use counter nonces, which cannot repeat under one key however many keys there are.

<Quiz id="q3" />

## Nonce reuse gives away the hash key {#gcm-nonce-reuse}

Suppose two messages are encrypted under the same key and the same nonce. They share the keystream, so $c \oplus c' = m \oplus m'$, the same leak as in [counter mode](/counter-mode-and-malleability). They also share the mask $E_k(J_0)$, which cancels when the tags are XORed:

$$
T \oplus T' = \mathrm{GHASH}_H(S) \oplus \mathrm{GHASH}_H(S') .
$$

The right side is a polynomial in $H$ whose coefficients the attacker can read off the two ciphertexts. Its roots are the candidates for $H$, and polynomials over finite fields can be factored efficiently. Antoine Joux described this in 2006 and called it the forbidden attack. With $H$ in hand, the attacker computes the mask $E_k(J_0) = T \oplus \mathrm{GHASH}_H(S)$ for that nonce and can then tag any ciphertext they like under it.

The damage goes further, because $H$ stays the same for the life of the key. Take an honest two-block message under a fresh nonce. Changing $c_1$ by $\delta$ and $c_2$ by $\delta H$ changes GHASH by $\delta H^3 \oplus \delta H \cdot H^2 = 0$, so the old tag still verifies. One repeated nonce therefore breaks integrity for every message under the key, where in plain counter mode it exposed one pair of plaintexts.

The smallest case can be solved by hand. With no associated data and two single-block messages of the same length, $S$ is the ciphertext block followed by the length block $L$, so $\mathrm{GHASH}_H(S) = cH^2 \oplus LH$. The $LH$ terms cancel and

$$
T \oplus T' = (c \oplus c') \, H^2 .
$$

Dividing gives $H^2$. Squaring is one-to-one in $GF(2^{128})$, so $H^2$ has exactly one square root, namely $(H^2)^{2^{127}}$. The program does this, then rewrites a payment it knows into one it wants.

```python title="nonce_reuse.py"
# Two AES-GCM messages under the same key and nonce give away the hash key H. For learning only.
from aesgcm import gcm_encrypt, gcm_decrypt, ghash, gf_mul, gf_pow, aes128, expand_key

key, nonce = bytes(range(16)), bytes(12)                 # the attacker knows neither
m1, m2 = b"pay Alice   $100", b"pay Carol   $250"        # one 16-byte block each, no AD
c1, t1 = gcm_encrypt(key, nonce, m1)
c2, t2 = gcm_encrypt(key, nonce, m2)

x = lambda a, b: bytes(p ^ q for p, q in zip(a, b))
num = lambda b: int.from_bytes(b, "big")
print("c1 xor c2 == m1 xor m2:", x(c1, c2) == x(m1, m2))

# T1 xor T2 = (C1 xor C2) * H^2: the length block and the mask E_k(J0) cancel.
h2 = gf_mul(num(t1) ^ num(t2), gf_pow(num(c1) ^ num(c2), (1 << 128) - 2))   # divide
h = gf_pow(h2, 1 << 127)                                 # the unique square root
L = 128                                                  # length block: 0 bits of AD, 128 of data
print("recovered H == E_k(0^128):", h == aes128(expand_key(key), 0))   # check only

# Knowing m1, rewrite the message and compute a tag that the receiver accepts.
mask = num(t1) ^ ghash(h, [num(c1), L])                  # E_k(J0) for this nonce
m3 = b"pay Mallory $999"
c3 = x(c1, x(m1, m3))
t3 = (ghash(h, [num(c3), L]) ^ mask).to_bytes(16, "big")
print("receiver decrypts forgery:", gcm_decrypt(key, nonce, c3, t3))
```

```text id="reuse-out"
c1 xor c2 == m1 xor m2: True
recovered H == E_k(0^128): True
receiver decrypts forgery: b'pay Mallory $999'
```

When the associated data also differs, the equation has more terms but stays small. In the textbook simplification that leaves out the length block, two single-block messages with different one-block associated data give a quadratic in $H$, with at most 2 roots: a guess between them is right with probability at least 1/2, and a second reused pair settles it. The real length block adds one to the degree and changes nothing in the conclusion. Longer messages give longer polynomials, and each further pair intersects the candidate lists.

The attack has been carried out against real servers. In 2016 Böck and colleagues scanned HTTPS servers and found some that repeated GCM nonces; against them they recovered plaintext XORs and $H$, and injected their own content into pages that browsers accepted as authentic. A receiver could try to detect reuse by remembering every nonce it has seen, but that costs memory proportional to $q$ for every key. The robust fixes are counter nonces, as TLS 1.3 uses, and replacing keys before the limits. The [next chapter](/nonce-misuse-resistance) builds modes that survive a repeated nonce.

<Quiz id="q4" />

## ChaCha20, the cipher half {#chacha20-core}

ChaCha20-Poly1305 joins two designs of Daniel Bernstein. Protocols that rely on it include TLS 1.3, OpenSSH, WireGuard and those built with the Noise framework, and it is the recommended AEAD where the processor has no AES instructions. The cipher half is [ChaCha20](/chacha20), recalled here only as far as the AEAD needs it.

ChaCha20 keeps a $4 \times 4$ matrix of 32-bit words: 4 constant words, 8 key words (a 256-bit key), 1 block counter and 3 nonce words (a 96-bit nonce). A quarter-round mixes four words $a, b, c, d$ with additions modulo $2^{32}$, XORs and left rotations:

$$
\begin{aligned}
a &\mathrel{+}= b;\ d \mathrel{\oplus}= a;\ d \lll 16;\\
c &\mathrel{+}= d;\ b \mathrel{\oplus}= c;\ b \lll 12;\\
a &\mathrel{+}= b;\ d \mathrel{\oplus}= a;\ d \lll 8;\\
c &\mathrel{+}= d;\ b \mathrel{\oplus}= c;\ b \lll 7.
\end{aligned}
$$

![A 4 by 4 grid of 32-bit words. Row 0 holds the four constant words. Rows 1 and 2 hold the eight key words k0 to k7. Row 3 holds the counter word and the three nonce words n0, n1, n2. To the right, two small grids show which cells a column quarter-round touches (one column, highlighted) and which a diagonal quarter-round touches (cells 0, 5, 10, 15, highlighted).](figures/chacha-state.svg)

*Figure 2. The ChaCha20 state, and the cells touched by one column round and one diagonal round.*

A double round applies the quarter-round to the four columns and then to the four diagonals, 8 quarter-rounds in all. Ten double rounds make the 20 rounds, and adding the original matrix to the result gives 64 bytes of keystream for one counter value; the addition keeps anyone from running the rounds backwards from the output.

The design uses only add, rotate and XOR (ARX). There are no table lookups whose addresses depend on secrets, so a plain implementation runs in constant time and has no cache-timing leak, and the 32-bit operations map well onto vector units such as SSE, AVX and NEON. A complete implementation is about 50 lines of C. The one thing ChaCha20 cannot use is the AES instructions, so on processors that have them AES is faster.

## Poly1305 {#poly1305}

Poly1305 is a one-time MAC that Bernstein published in 2005. It is built like GHASH, with the field changed. It evaluates a polynomial modulo the prime $p = 2^{130} - 5$. Its key is a pair $(r, s)$ of 16-byte numbers, read in little-endian order, and it must be used for one message only.

> [!DEFINITION] Poly1305
> Split the message into 16-byte blocks. Turn block $i$ into a number $\overline m_i$ by appending the byte 0x01 and reading it little-endian (a short last block gets the 0x01 right after its bytes). For $q$ blocks,
> $$
> \begin{aligned}
> T = \Bigl(\bigl(\textstyle\sum_{i=1}^{q} \overline m_i\, r^{\,q-i+1}\bigr) &\bmod p\\
> {} + s\Bigr) &\bmod 2^{128} .
> \end{aligned}
> $$

The appended byte makes trailing zeros count: without it, a block ending in a zero byte and the same block one byte shorter would give the same number.

**Why $2^{130} - 5$.** The prime sits just below $2^{130}$, which is larger than every 17-byte block value (each is below $2^{129}$), so every block value is smaller than $p$ and the sum is a true polynomial evaluation. Being so close to a power of two also makes reduction cheap. Since $2^{130} \equiv 5 \pmod p$, the part of a product above bit 130 is multiplied by 5 and added back to the low part. For instance $3 \cdot 2^{130} + 7 \equiv 3 \cdot 5 + 7 = 22 \pmod p$.

**Clamping.** Before use, 22 of the 128 bits of $r$ are forced to zero. Seen as four 32-bit limbs, the top 4 bits of every limb are cleared (16 bits) and the bottom 2 bits of the upper three limbs (6 more). That leaves $2^{106}$ possible values of $r$, and it keeps the partial products small enough that a 64-bit multiplier can add many of them without overflow.

**Security.** Bernstein proved that for two different messages of at most $L$ bytes, a forgery attempt succeeds with probability at most $8\lceil L/16 \rceil / 2^{106}$. The reason is the GHASH argument again: the difference of the two polynomials has degree $d = \lceil L/16 \rceil$ and so at most $d$ roots, now among $2^{106}$ possible $r$ values. The extra factor 8 in Bernstein's bound comes from the final reduction mod $2^{128}$, which lets one tag difference correspond to up to eight different values of the polynomial modulo $p$. A 48-byte message has 3 blocks, so

$$
\begin{aligned}
T = \bigl((\overline m_1 r^3 + \overline m_2 r^2 + \overline m_3 r) &\bmod p\\
{} + s\bigr) &\bmod 2^{128},
\end{aligned}
$$

a polynomial of degree 3 in $r$, and the forgery bound is $8 \cdot 3/2^{106} = 24/2^{106}$, about $2^{-101}$. The key has to be fresh for each message: two tags under the same $(r, s)$ can be subtracted, which removes $s$ and leaves a polynomial equation that gives up $r$.

| | GHASH (in GCM) | Poly1305 |
|---|---|---|
| Arithmetic | $GF(2^{128})$ | integers modulo $2^{130} - 5$ |
| Operations | XOR and carry-less multiply | addition and integer multiply |
| Processor support | carry-less multiply instruction | ordinary multipliers suffice |
| Fast in plain software | no, it needs that instruction | yes |
| Hash key | one $H$ for the life of the key | a fresh $(r, s)$ per message |

The last row is the one that matters most when something goes wrong, as the next section shows.

<Quiz id="q5" />

## The ChaCha20-Poly1305 construction {#construction}

The AEAD standardised in RFC 8439 uses ChaCha20 twice under the same key and nonce.

1. Block 0 of ChaCha20 gives the one-time Poly1305 key: its first 32 bytes are $(r, s)$.
2. Blocks 1, 2, 3, ... give the keystream that encrypts the plaintext, as in counter mode.
3. Poly1305 runs over $\mathrm{pad}(A) \,\|\, \mathrm{pad}(C) \,\|\, \mathrm{len}(A) \,\|\, \mathrm{len}(C)$, where pad adds zero bytes up to a multiple of 16 and the lengths are byte counts written as 8-byte little-endian numbers.

Decryption derives $(r, s)$ the same way, recomputes the tag over $A$ and $C$, and decrypts only if the tags match: encrypt-then-MAC, as in GCM.

![Left: ChaCha20 with key k, nonce N and counter 0 produces a 64-byte block; its first 32 bytes become the Poly1305 key r and s. Middle: ChaCha20 with counters 1, 2 and so on produces keystream, which is XORed with the plaintext m to give the ciphertext c. Right: the Poly1305 box reads A and c, each padded with zeros, followed by the two 8-byte lengths; it uses r and s and outputs the 16-byte tag T.](figures/chachapoly.svg)

*Figure 3. ChaCha20-Poly1305: block 0 keys the MAC, the later blocks encrypt.*

The program implements the whole AEAD and XChaCha20 (the next section) and checks them against the RFC's test vectors. The part below is Poly1305 and the construction.

```python id="chachapoly-core"
P = (1 << 130) - 5
CLAMP = int("0ffffffc0ffffffc0ffffffc0fffffff", 16)     # clears 22 of the 128 bits of r


def poly1305(otk, msg):                  # otk = r || s, 32 bytes, used for one message only
    r = int.from_bytes(otk[:16], "little") & CLAMP
    s = int.from_bytes(otk[16:], "little")
    acc = 0
    for i in range(0, len(msg), 16):
        n = int.from_bytes(msg[i:i + 16] + b"\x01", "little")     # the block with 0x01 appended
        acc = (acc + n) * r % P                                    # Horner's rule mod 2^130 - 5
    return ((acc + s) % (1 << 128)).to_bytes(16, "little")


def pad16(b):
    return b + bytes(-len(b) % 16)


def seal(key, nonce, pt, ad=b""):
    otk = chacha_block(key, 0, nonce)[:32]                   # block 0 gives the Poly1305 key
    ct = chacha20_xor(key, 1, nonce, pt)                     # blocks 1, 2, ... encrypt
    mac_input = pad16(ad) + pad16(ct) + struct.pack("<QQ", len(ad), len(ct))
    return ct, poly1305(otk, mac_input)
```

<details><summary>Full program: ChaCha20-Poly1305 and XChaCha20, with the published test vectors</summary>

```python title="chachapoly.py"
# ChaCha20-Poly1305 and XChaCha20 written from RFC 8439 and the XChaCha20 draft, for learning only.
# Real systems use a vetted cryptographic library.
import hmac
import struct

M32 = (1 << 32) - 1
SIGMA = list(struct.unpack("<4I", b"expand 32-byte k"))


def rotl(v, n):
    return ((v << n) | (v >> (32 - n))) & M32


def quarter(s, a, b, c, d):              # add, rotate, XOR on four of the sixteen words
    s[a] = (s[a] + s[b]) & M32; s[d] = rotl(s[d] ^ s[a], 16)
    s[c] = (s[c] + s[d]) & M32; s[b] = rotl(s[b] ^ s[c], 12)
    s[a] = (s[a] + s[b]) & M32; s[d] = rotl(s[d] ^ s[a], 8)
    s[c] = (s[c] + s[d]) & M32; s[b] = rotl(s[b] ^ s[c], 7)


def rounds(state):                       # 10 double rounds = 20 rounds
    s = list(state)
    for _ in range(10):
        for a, b, c, d in ((0, 4, 8, 12), (1, 5, 9, 13), (2, 6, 10, 14), (3, 7, 11, 15),    # columns
                           (0, 5, 10, 15), (1, 6, 11, 12), (2, 7, 8, 13), (3, 4, 9, 14)):   # diagonals
            quarter(s, a, b, c, d)
    return s


def chacha_block(key, counter, nonce):   # 4 constants, 8 key words, 1 counter word, 3 nonce words
    state = SIGMA + list(struct.unpack("<8I", key)) + [counter] + list(struct.unpack("<3I", nonce))
    out = rounds(state)
    return struct.pack("<16I", *[(x + y) & M32 for x, y in zip(out, state)])     # add the input back


def chacha20_xor(key, counter, nonce, data):
    out = bytearray()
    for i in range(0, len(data), 64):
        pad = chacha_block(key, counter + i // 64, nonce)
        out += bytes(a ^ b for a, b in zip(data[i:i + 64], pad))
    return bytes(out)


def hchacha20(key, nonce16):             # XChaCha20's subkey: rows 0 and 3 after 20 rounds, no addition
    s = rounds(SIGMA + list(struct.unpack("<8I", key)) + list(struct.unpack("<4I", nonce16)))
    return struct.pack("<8I", *(s[0:4] + s[12:16]))


P = (1 << 130) - 5
CLAMP = int("0ffffffc0ffffffc0ffffffc0fffffff", 16)     # clears 22 of the 128 bits of r


def poly1305(otk, msg):                  # otk = r || s, 32 bytes, used for one message only
    r = int.from_bytes(otk[:16], "little") & CLAMP
    s = int.from_bytes(otk[16:], "little")
    acc = 0
    for i in range(0, len(msg), 16):
        n = int.from_bytes(msg[i:i + 16] + b"\x01", "little")     # the block with 0x01 appended
        acc = (acc + n) * r % P                                    # Horner's rule mod 2^130 - 5
    return ((acc + s) % (1 << 128)).to_bytes(16, "little")


def pad16(b):
    return b + bytes(-len(b) % 16)


def seal(key, nonce, pt, ad=b""):
    otk = chacha_block(key, 0, nonce)[:32]                   # block 0 gives the Poly1305 key
    ct = chacha20_xor(key, 1, nonce, pt)                     # blocks 1, 2, ... encrypt
    mac_input = pad16(ad) + pad16(ct) + struct.pack("<QQ", len(ad), len(ct))
    return ct, poly1305(otk, mac_input)


def open_(key, nonce, ct, tag, ad=b""):
    otk = chacha_block(key, 0, nonce)[:32]
    mac_input = pad16(ad) + pad16(ct) + struct.pack("<QQ", len(ad), len(ct))
    if not hmac.compare_digest(poly1305(otk, mac_input), tag):    # verify before decrypting
        return None
    return chacha20_xor(key, 1, nonce, ct)


def xseal(key, nonce24, pt, ad=b""):     # XChaCha20-Poly1305: 24-byte nonce
    return seal(hchacha20(key, nonce24[:16]), bytes(4) + nonce24[16:], pt, ad)


if __name__ == "__main__":
    s = list(struct.unpack(">4I", bytes.fromhex("11111111010203049b8d6f4301234567"))) + [0] * 12
    quarter(s, 0, 1, 2, 3)
    ok = struct.pack(">4I", *s[:4]).hex() == "ea2a92f4cb1cf8ce4581472e5881c4bb"
    print("quarter round (RFC 8439 2.1.1):", "OK" if ok else "FAIL")
    k = bytes(range(32))
    blk = chacha_block(k, 1, bytes.fromhex("000000090000004a00000000"))
    ok = blk.hex().startswith("10f1e7e4d13b5915500fdd1fa32071c4")
    print("block function (RFC 8439 2.3.2):", "OK" if ok else "FAIL")
    otk = bytes.fromhex("85d6be7857556d337f4452fe42d506a80103808afb0db2fd4abff6af4149f51b")
    ok = poly1305(otk, b"Cryptographic Forum Research Group").hex() == "a8061dc1305136c6c22b8baf0c0127a9"
    print("Poly1305 (RFC 8439 2.5.2):", "OK" if ok else "FAIL", "| free bits in r:", bin(CLAMP).count("1"))
    key, ad = bytes(range(0x80, 0xA0)), bytes.fromhex("50515253c0c1c2c3c4c5c6c7")
    pt = (b"Ladies and Gentlemen of the class of '99: If I could offer you only one tip for "
          b"the future, sunscreen would be it.")
    ct, tag = seal(key, bytes.fromhex("070000004041424344454647"), pt, ad)
    ok = tag.hex() == "1ae10b594f09e26a7e902ecbd0600691" and ct.hex().startswith("d31a8d34648e60db7b86afbc")
    print("AEAD (RFC 8439 2.8.2):", "OK" if ok else "FAIL", "|", len(pt), "bytes, tag", tag.hex()[:8] + "...")
    bad = bytes([ct[0] ^ 1]) + ct[1:]
    print("one ciphertext bit flipped:", open_(key, bytes.fromhex("070000004041424344454647"), bad, tag, ad))
    sub = hchacha20(k, bytes.fromhex("000000090000004a0000000031415927"))
    ok = sub.hex() == "82413b4227b27bfed30e42508a877d73a0f9e4d58a74a853c12ec41326d3ecdc"
    print("HChaCha20 (XChaCha20 draft 2.2.1):", "OK" if ok else "FAIL")
    ct, tag = xseal(key, bytes(range(0x40, 0x58)), pt, ad)
    ok = tag.hex() == "c0875924c1c7987947deafd8780acf49" and ct.hex().startswith("bd6d179d3e83d43b95765794")
    print("XChaCha20-Poly1305 (draft A.3.1):", "OK" if ok else "FAIL")
```

</details>

```text id="chachapoly-out"
quarter round (RFC 8439 2.1.1): OK
block function (RFC 8439 2.3.2): OK
Poly1305 (RFC 8439 2.5.2): OK | free bits in r: 106
AEAD (RFC 8439 2.8.2): OK | 114 bytes, tag 1ae10b59...
one ciphertext bit flipped: None
HChaCha20 (XChaCha20 draft 2.2.1): OK
XChaCha20-Poly1305 (draft A.3.1): OK
```

**Security.** Confidentiality rests on ChaCha20 being a pseudorandom function. Integrity comes from Poly1305, whose guarantee is information-theoretic once each nonce supplies a fresh key, and the encrypt-then-MAC theorem combines the two into IND-CCA security and ciphertext integrity. Roughly,

$$
\mathrm{Adv} \le \mathrm{Adv}^{\text{PRF}}_{\text{ChaCha20}}(B) + \frac{q\,\ell_{\max}}{2^{106}},
$$

with $\ell_{\max}$ the longest Poly1305 input in 16-byte blocks.

**Nonce reuse.** A repeated nonce repeats the keystream, so $c_1 \oplus c_2 = m_1 \oplus m_2$ exactly as before. It also repeats the Poly1305 key $(r, s)$, and from $(c_1, T_1)$ and $(c_2, T_2)$ the attacker can solve for it and forge messages under that nonce. The damage is limited to that nonce: every other nonce gets its own $(r, s)$ from its own block 0, so messages under other nonces stay unforgeable, whereas in GCM the recovered $H$ serves for every nonce. This makes ChaCha20-Poly1305 more forgiving, but a repeated nonce still leaks plaintext and still allows forgeries, and it remains a bug to be prevented.

<Quiz id="q6" />

**The IETF layout.** Bernstein's original ChaCha20 splits the last four words into a nonce of 64 bits and a counter of 64 bits. RFC 7539 (2015), replaced by RFC 8439 (2018), gives the nonce 96 bits and the counter 32, so one nonce can encrypt at most $2^{32}$ blocks of 64 bytes, which is 256 GiB. Libraries built on the two layouts do not interoperate, and code that mixes them can repeat keystream without either side noticing.

## Longer nonces: XChaCha20 {#xchacha20}

With random 96-bit nonces, the birthday bound says a repeat becomes likely around $2^{48}$ messages under one key, which forces the strict limits of the [GCM section](#gcm-bounds). XChaCha20-Poly1305 takes a 192-bit (24-byte) nonce instead, pushing the threshold to about $2^{96}$ messages, so a random nonce is safe for any realistic volume.

It works in two steps. HChaCha20 runs the 20 ChaCha20 rounds on the key and the first 16 bytes of the nonce, without the final addition, and outputs words 0 to 3 and 12 to 15 of the result as a 256-bit subkey. Then ordinary ChaCha20-Poly1305 runs with that subkey and a 12-byte nonce made of 4 zero bytes and the last 8 bytes of the long nonce. The last two lines of the program's output check both steps against the published vectors. XChaCha20-Poly1305 is the default AEAD in libsodium and is offered by Google's Tink.

The idea is general: derive a subkey from part of a long nonce with a pseudorandom function, and use the rest as the nonce. It works for any AEAD; AES-256-GCM could be extended the same way, although no standard does so.


## Choosing between AES-GCM and ChaCha20-Poly1305 {#choosing}

Both are secure when used correctly, so the choice is about speed and side channels on the machine at hand. With AES instructions, AES-GCM runs below 1 cycle per byte and ChaCha20-Poly1305 at about 1.5 to 2. Without them, table-based AES-GCM costs more than 10 cycles per byte and leaks through cache timing, while ChaCha20-Poly1305 stays near 4 cycles per byte and constant time. The rough throughputs for large messages on recent x86-64 processors are these.

| AEAD | With AES instructions | Without |
|---|---|---|
| AES-128-GCM | 6 to 8 GB/s | 0.3 to 0.5 GB/s |
| AES-256-GCM | 5 to 7 GB/s | 0.2 to 0.4 GB/s |
| ChaCha20-Poly1305 | 2 to 3 GB/s | 1.5 to 2.5 GB/s |

ChaCha20-Poly1305 is consistent; AES-GCM swings by an order of magnitude with the hardware. For short messages, fixed costs such as the key schedule and deriving the Poly1305 key can dominate both. The common belief that GCM is always faster holds only where AES instructions exist.

The usual recommendation follows. Use AES-256-GCM where AES acceleration exists, as on modern x86-64 and ARMv8 processors. Use ChaCha20-Poly1305 on phones and embedded parts without it, in pure software, and wherever side channels are a concern. TLS 1.3 offers both and lets the two ends negotiate.

The history shows the same reasoning. In 2014 Google deployed ChaCha20-Poly1305 in Chrome and on its servers because many Android phones had ARM processors without AES instructions. The IETF published RFC 7539 in 2015 and RFC 8439 in 2018. TLS 1.3 (RFC 8446, 2018) defines five cipher suites, including AES-GCM and ChaCha20-Poly1305. WireGuard uses ChaCha20-Poly1305 alone, OpenSSH made it its default in 2014, and the Noise framework, used by WhatsApp and the Lightning Network, offers it.

<Quiz id="q7" />

## A last exercise: a fleet of devices {#last-exercise}

A company runs $2^{10}$ devices. Each has its own AES-128-GCM key and sends $2^{40}$ messages over the key's lifetime with random 96-bit nonces. Estimate the chance that some device repeats a nonce, say what that would cost, and propose two fixes.

> [!SOLUTION] Show solution
> 1. One key repeats a nonce with probability about $q^2/2^{97}$ with $q = 2^{40}$:
> $$
> \frac{2^{80}}{2^{97}} = 2^{-17} .
> $$
> 2. Over $2^{10}$ independent keys the chance is at most $2^{10} \cdot 2^{-17} = 2^{-7}$, about 0.8%.
> 3. Each key is used for $2^{8}$ times more messages than NIST's limit of $2^{32}$ for random nonces.
> 4. A repeat leaks one plaintext XOR and, worse, the hash key $H$ of that device, so its messages can be forged for the rest of the key's life.
> 5. Counter nonces (a message number per key) bring the chance to zero, provided the counter survives reboots. Alternatively, XChaCha20-Poly1305 with random 192-bit nonces gives about $q^2/2^{193} = 2^{-113}$ per key.

## Sources {#sources}

- D. McGrew and J. Viega, "The Security and Performance of the Galois/Counter Mode (GCM) of Operation", INDOCRYPT 2004.
- M. Dworkin, NIST SP 800-38D, "Recommendation for Block Cipher Modes of Operation: Galois/Counter Mode (GCM) and GMAC", November 2007.
- J. Jonsson, "On the Security of CTR + CBC-MAC", SAC 2002.
- A. Joux, "Authentication Failures in NIST Version of GCM", comments to NIST, 2006.
- H. Böck, A. Zauner, S. Devlin, J. Somorovsky and P. Jovanovic, "Nonce-Disrespecting Adversaries: Practical Forgery Attacks on GCM in TLS", USENIX WOOT 2016.
- D. J. Bernstein, "The Poly1305-AES Message-Authentication Code", FSE 2005.
- D. J. Bernstein, "ChaCha, a Variant of Salsa20", 2008.
- Y. Nir and A. Langley, RFC 8439, "ChaCha20 and Poly1305 for IETF Protocols", June 2018.
- A. Langley, W. Chang, N. Mavrogiannopoulos, J. Strombergson and S. Josefsson, RFC 7905, "ChaCha20-Poly1305 Cipher Suites for Transport Layer Security (TLS)", June 2016.
- S. Arciszewski, "XChaCha: eXtended-nonce ChaCha and AEAD_XChaCha20_Poly1305", IRTF CFRG Internet-Draft.
- E. Rescorla, RFC 8446, the specification of TLS 1.3, August 2018.
