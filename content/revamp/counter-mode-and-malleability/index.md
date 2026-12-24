---
title: "Counter Mode and Why Encryption Alone Is Not Enough"
slug: "counter-mode-and-malleability"
date: "2026-12-24"
updated: "2026-12-24"
description: "Counter mode turns a block cipher into a fast, parallel stream cipher with a clean security bound, provided nonces never repeat. Its ciphertexts are also easy to modify, which is why real systems pair encryption with a MAC as encrypt-then-MAC or use an authenticated mode."
tags: [cryptography, ctr-mode, nonces, birthday-bound, malleability, authenticated-encryption, aead, encrypt-then-mac]
series: "cryptography"
series_order: 22
teaches: [ctr-mode, ctr-random-access, ctr-security-bound, nonce-counter-layout, nonce-strategies, tls13-record-nonce, block-size-data-limit, malleability, cbc-bit-flipping, confidentiality-vs-integrity, aead-definition, int-ctxt, associated-data, generic-composition, encrypt-then-mac, aead-api-design]
mentions: [ind-cpa, ind-cca, prf, prp-prf-switching-lemma, birthday-bound, two-time-pad, padding-oracle-attack, wep, crc-32, lucky-thirteen, aes-xts, ocb-mode, key-derivation-function, hmac, suf-cma]
prerequisites: [ecb-cbc-and-classical-modes, pseudorandomness, indistinguishability-and-unforgeability, probability-for-cryptographers, perfect-secrecy-and-stream-ciphers]
merged_from: []
---

ECB and CBC, the best-known modes of the previous chapter, pass the message itself through the block cipher. Counter mode does something different: it encrypts a run of counter values and uses the results as a keystream, so the block cipher never touches the message. That one change makes CTR parallel, free of padding and easy to analyse, and it sits inside both of the authenticated ciphers used on the web today, AES-GCM and ChaCha20-Poly1305.

The second half of the chapter is about a property that CTR shares with every mode seen so far. An attacker who cannot read a ciphertext can often still change it in useful ways. Working out exactly how leads to authenticated encryption, which is the interface real systems use.

**Prerequisites:** [the classical modes](/ecb-cbc-and-classical-modes) (CBC, padding and the padding-oracle attack), [pseudorandom functions and permutations](/pseudorandomness), [IND-CPA and MAC unforgeability](/indistinguishability-and-unforgeability), the [birthday bound](/probability-for-cryptographers) and [the two-time pad](/perfect-secrecy-and-stream-ciphers).

## Counter mode: a keystream from counting {#ctr}

Counter mode (CTR) works with any block cipher $E$ whose blocks are $n$ bits long; for AES, $n = 128$. To encrypt a message split into blocks $m_1, \dots, m_t$, the sender picks a **nonce** $N$, an $n$-bit value that must not be used twice with the same key, and computes

$$
c_i = m_i \oplus E_k(N + i), \qquad i = 1, \dots, t.
$$

The ciphertext is $N \,\|\, c_1 \,\|\, \cdots \,\|\, c_t$. The sum $N + i$ is ordinary addition modulo $2^n$, or, in the split layouts described [below](#nonce-layouts), a fixed nonce field followed by a counter field that counts up. The values $E_k(N+1), E_k(N+2), \dots$ form a keystream, so CTR uses the block cipher as a keystream generator and behaves as a stream cipher. Decryption is the same XOR with the same keystream, and both sides only ever run $E_k$ forwards, so an implementation never needs the cipher's inverse.

![Three columns. In each, a counter value enters the block cipher E under key k, and the output is XORed with a message block to give a ciphertext block. No column uses anything from another column.](figures/ctr-mode.svg)

*Figure 1. Counter mode. The cipher encrypts counter values, and the message only meets the keystream at the XOR.*

**No padding.** If the last block $m_t$ is shorter than $n$ bits, the sender uses only the first $|m_t|$ bits of $E_k(N+t)$ and throws the rest away. The ciphertext is exactly as long as the message, plus the nonce. CBC with PKCS#7 padding, by comparison, turns a 20-byte message into 32 bytes, and a 16-byte message also into 32 bytes, since a full block of padding is added. With no padding there is also no padding check, so the padding-oracle attack has nothing to probe.

Lipmaa, Rogaway and Wagner argued for CTR in their comments to NIST in 2000, while NIST was choosing modes for AES, and NIST standardised it in SP 800-38A in 2001. It is now the most widely used mode, because GCM and ChaCha20-Poly1305 both encrypt with a counter-mode keystream.

The program below runs CTR over a small AES-128 written from the AES standard, kept in a helper module whose full text is in the box after the output. Like every program in this series it is for learning; real systems use a vetted library.

```python title="ctr.py"
from aes import expand, encrypt_block


def ctr(key, first, data):
    """XOR data with E_k(first), E_k(first + 1), ...; the same call decrypts."""
    rk, out = expand(key), bytearray()
    for i in range(0, len(data), 16):
        counter = ((first + i // 16) % 2**128).to_bytes(16, "big")
        pad = encrypt_block(rk, counter)
        out += bytes(m ^ p for m, p in zip(data[i:i + 16], pad))  # zip stops at a short last block
    return bytes(out)


if __name__ == "__main__":                 # NIST SP 800-38A, example F.5.1 (CTR-AES128)
    key = bytes.fromhex("2b7e151628aed2a6abf7158809cf4f3c")
    first = int("f0f1f2f3f4f5f6f7f8f9fafbfcfdfeff", 16)
    pt = bytes.fromhex("6bc1bee22e409f96e93d7e117393172aae2d8a571e03ac9c9eb76fac45af8e51"
                       "30c81c46a35ce411e5fbc1191a0a52eff69f2445df4f9b17ad2b417be66c3710")
    ct = bytes.fromhex("874d6191b620e3261bef6864990db6ce9806f66b7970fdff8617187bb9fffdff"
                       "5ae4df3edbd5d35e5b4f09020db03eab1e031dda2fbe03d1792170a0f3009cee")
    print("standard vector matches:", ctr(key, first, pt) == ct)
    short = ctr(key, first, pt[:20])
    print("20-byte message gives", len(short), "bytes, a prefix of the full one:", ct.startswith(short))
    print("block 3 alone:", ctr(key, first + 2, ct[32:48]).hex())
```

```text id="ctr-out"
standard vector matches: True
20-byte message gives 20 bytes, a prefix of the full one: True
block 3 alone: 30c81c46a35ce411e5fbc1191a0a52ef
```

The argument `first` is the first counter block, $N + 1$ in the notation above. The first line reproduces the standard's four-block example. The second encrypts only the first 20 bytes and gets back 20 bytes, equal to the start of the full ciphertext. The third decrypts the third block on its own by starting the counter two steps later, which is the subject of the next section.

<details><summary>Full program: the AES-128 helper module</summary>

```python title="aes.py"
"""AES-128 from FIPS 197, written for learning (real systems use a vetted library).

The S-box is computed from its definition (inverse in GF(2^8), then the affine map), so no table is copied.
Importing the module checks the FIPS 197 Appendix C.1 example in both directions.
"""


def xtime(a):                         # multiply by x modulo x^8 + x^4 + x^3 + x + 1
    return ((a << 1) ^ 0x1B) & 0xFF if a & 0x80 else a << 1


def mul(a, b):                        # multiply in GF(2^8)
    r = 0
    while b:
        if b & 1:
            r ^= a
        a, b = xtime(a), b >> 1
    return r


def make_sbox():
    inv = [0] + [next(y for y in range(1, 256) if mul(x, y) == 1) for x in range(1, 256)]
    rotl = lambda b, k: ((b << k) | (b >> (8 - k))) & 0xFF
    return [inv[x] ^ rotl(inv[x], 1) ^ rotl(inv[x], 2) ^ rotl(inv[x], 3) ^ rotl(inv[x], 4) ^ 0x63
            for x in range(256)]


SBOX = make_sbox()
INV_SBOX = [SBOX.index(y) for y in range(256)]


def expand(key):                      # 11 round keys of 16 bytes for a 16-byte key
    w, rc = [list(key[4 * i:4 * i + 4]) for i in range(4)], 1
    for i in range(4, 44):
        t = w[i - 1][:]
        if i % 4 == 0:
            t = [SBOX[b] for b in t[1:] + t[:1]]
            t[0] ^= rc
            rc = xtime(rc)
        w.append([a ^ b for a, b in zip(w[i - 4], t)])
    return [sum(w[4 * r:4 * r + 4], []) for r in range(11)]


def mix(col, m):                      # one column times the circulant matrix with first row m
    return [mul(m[0], col[i]) ^ mul(m[1], col[(i + 1) % 4]) ^ mul(m[2], col[(i + 2) % 4]) ^ mul(m[3], col[(i + 3) % 4])
            for i in range(4)]


def encrypt_block(rk, block):         # state bytes in column order, index = row + 4 * column
    s = [b ^ k for b, k in zip(block, rk[0])]
    for r in range(1, 11):
        s = [SBOX[b] for b in s]
        s = [s[(i + 4 * (i % 4)) % 16] for i in range(16)]                     # ShiftRows
        if r < 10:
            s = sum((mix(s[j:j + 4], (2, 3, 1, 1)) for j in range(0, 16, 4)), [])   # MixColumns
        s = [b ^ k for b, k in zip(s, rk[r])]
    return bytes(s)


def decrypt_block(rk, block):
    s = list(block)
    for r in range(10, 0, -1):
        s = [b ^ k for b, k in zip(s, rk[r])]
        if r < 10:
            s = sum((mix(s[j:j + 4], (14, 11, 13, 9)) for j in range(0, 16, 4)), [])  # InvMixColumns
        s = [s[(i - 4 * (i % 4)) % 16] for i in range(16)]                     # InvShiftRows
        s = [INV_SBOX[b] for b in s]
    return bytes(b ^ k for b, k in zip(s, rk[0]))


_rk = expand(bytes(range(16)))                                   # FIPS 197, Appendix C.1
_pt, _ct = bytes.fromhex("00112233445566778899aabbccddeeff"), bytes.fromhex("69c4e0d86a7b0430d8cdb78070b4c55a")
assert encrypt_block(_rk, _pt) == _ct and decrypt_block(_rk, _ct) == _pt, "AES-128 does not match FIPS 197"
```

</details>

<Quiz id="q1" />

## Parallel work and random access {#random-access}

Each keystream block depends only on $N$ and its index $i$. Nothing links block 5 to block 4, so a processor with several AES units can encrypt several blocks at once, and a sender can even compute keystream before the message exists, because the counter values are known in advance. CBC encryption is strictly sequential by comparison: $c_i$ cannot start until $c_{i-1}$ is finished.

The same property gives **random access**. To read block $j$, the receiver computes $m_j = c_j \oplus E_k(N + j)$, one cipher call, wherever block $j$ sits in the message.

> [!EXAMPLE] Reading one sector of an encrypted file
> A 1 GB file, $2^{30}$ bytes, is stored in sectors of 4 KB (4096 bytes). AES blocks are 16 bytes, so one sector holds $4096/16 = 256$ blocks, and reading any sector, first or last, costs 256 AES calls under CTR.
>
> Now change one byte in the first sector of a file encrypted as a single CBC chain. Every later ciphertext block depends on the block that changed, so almost all of the file's $2^{30}/16 = 2^{26}$ blocks must be encrypted again. Disk encryption avoids this by giving each sector its own IV or tweak, so a change stays inside its sector.

Random access has a trap for anyone who edits data in place. If block $j$ is changed and written back under the same counter value, the old and new versions share keystream, and the [nonce-reuse attack](#nonce-strategies) below applies to them. This is one reason disk encryption uses tweakable modes such as XTS instead of plain CTR; the hardware-security chapter on [modes for memory and storage](/cipher-modes-for-memory-and-storage) covers them.

<Quiz id="q2" />

## How secure is counter mode? {#ctr-security}

CTR has one of the cleanest security proofs of any mode. In the statement, the adversary asks for encryptions of messages of its choice, and $\sigma$ is the total number of blocks in all of them.

> [!THEOREM] Security of CTR with random nonces
> If $E$ is a secure pseudorandom function, CTR with uniformly random nonces is IND-CPA secure. For every adversary $A$ whose encryption queries total $\sigma$ blocks, there is a PRF adversary $B$, running in about the same time as $A$, with
>
> $$
> \mathrm{Adv}^{\mathrm{cpa}}_{\mathrm{CTR}}(A) \le \mathrm{Adv}^{\mathrm{prf}}_{E}(B) + \frac{\sigma^2}{2^n}.
> $$

The first term is the price of pretending that AES is a truly random function. The second is the chance that two encryptions use overlapping ranges of counter values, so that some keystream block is used twice. Bellare, Desai, Jokipii and Rogaway proved bounds of this form in 1997.

> [!PROOF]
> The proof moves through three games, each a small change from the one before.
>
> 1. **Game 0** plays IND-CPA exactly as defined, encrypting with $E_k$ under fresh random nonces.
> 2. **Game 1** replaces $E_k$ by a truly random function $f$. An adversary that behaves differently in the two games gives a distinguisher $B$: it runs $A$, answers $A$'s queries using its own oracle (either $E_k$ or $f$), and outputs what $A$ outputs. The two games therefore differ by at most $\mathrm{Adv}^{\mathrm{prf}}_E(B)$.
> 3. **Game 2** is Game 1, except that it stops if two queries used a common counter value. Until that happens the games are identical, so they differ by at most the probability of the event. Without a repeat, every input to $f$ is new, every keystream block is independent and uniform, and each ciphertext is a one-time pad of its message. The challenge ciphertext then says nothing about which message was encrypted, and the advantage in Game 2 is 0.
>
> It remains to bound the repeat. Message $a$ uses counters $N_a + 1, \dots, N_a + t_a$. The ranges of messages $a$ and $b$ overlap only if $N_b$ falls in a window of $t_a + t_b - 1$ values around $N_a$, which happens with probability less than $(t_a + t_b)/2^n$. Summing over the pairs of $q$ messages,
>
> $$
> \sum_{a<b} \frac{t_a + t_b}{2^n} = \frac{(q-1)\,\sigma}{2^n} \le \frac{\sigma^2}{2^n}.
> $$

AES is a permutation, and the theorem asks for a function. The PRP/PRF switching lemma from the [pseudorandomness chapter](/pseudorandomness) says that an adversary making $\sigma$ queries distinguishes a random $n$-bit permutation from a random $n$-bit function with probability at most $\sigma^2/2^{n+1}$, so starting from a PRP adds that one term. For $n = 128$ the difference is immaterial.

> [!EXAMPLE] The bound for AES-128
> A system encrypts $q = 2^{32}$ messages of 1 KB each under one AES-128 key. Each message is $1024/16 = 64 = 2^6$ blocks, so $\sigma = 2^{32} \cdot 2^6 = 2^{38}$ blocks, which is $2^{42}$ bytes or 4 TiB of data. The collision term is
>
> $$
> \frac{(2^{38})^2}{2^{128}} = \frac{2^{76}}{2^{128}} = 2^{-52},
> $$
>
> which is less than one in $10^{15}$.

The term grows with the square of the data, which is the shape of every birthday bound: twice the data under one key gives four times the term. The [data limits](#data-limits) later in the chapter come from this.

<Quiz id="q3" />

## Fitting a nonce and a counter into one block {#nonce-layouts}

The theorem adds the block index to a full-width random nonce. Most standards instead split the counter block into two fields, a nonce that stays fixed for the whole message and a counter that numbers its blocks. Where the split falls decides two limits at once: how long one message may be, and how many nonces are available.

![Three bars, each the width of one counter block. AES-GCM puts a long nonce field first and a short counter last. ChaCha20 puts the short counter first and the long nonce after it. The third bar splits the block evenly between nonce and counter.](figures/nonce-layouts.svg)

*Figure 2. Three ways to divide the counter block between nonce and counter.*

- **AES-GCM** (NIST SP 800-38D) uses a 96-bit nonce followed by a 32-bit counter. Counter value 1 encrypts the block that masks the authentication tag, and the message blocks use 2, 3 and onwards. A 32-bit counter allows about $2^{32}$ blocks per nonce, $2^{32} \cdot 16 = 2^{36}$ bytes or 64 GiB; the standard's exact limit is $2^{32} - 2$ blocks, because counters 0 and 1 never encrypt message data.
- **ChaCha20** (RFC 8439) is not a block cipher, but it uses the same idea. Its 512-bit state ends with a 32-bit block counter followed by a 96-bit nonce, and each block of keystream is 64 bytes, so one nonce covers $2^{32} \cdot 64 = 2^{38}$ bytes, 256 GiB.
- A **64-bit nonce with a 64-bit counter** allows messages of up to $2^{64}$ blocks. The price is a nonce space of only $2^{64}$, and random 64-bit nonces are expected to collide after about $2^{32}$ messages.
- At the far end, a **128-bit nonce with no counter field** leaves one cipher call per nonce, so every block would need a nonce of its own.

A message that runs past its counter field is a bug. In the GCM split, a message longer than $2^{32} - 2$ blocks would wrap the counter field back to 0 and then on to 1 and 2, reusing the tag mask and the keystream of the message's own first blocks, so implementations must refuse longer messages.

## Choosing nonces {#nonce-strategies}

All of CTR's security rests on one rule: a nonce must not repeat under the same key. If two messages $m$ and $m'$ are encrypted with the same $N$, they use the same keystream $S$, and

$$
c \oplus c' = (m \oplus S) \oplus (m' \oplus S) = m \oplus m'.
$$

This is the two-time pad. An attacker who knows or guesses part of one message reads the matching part of the other directly. There are three ways to keep nonces unique.

**Random nonces.** The sender draws $N$ at random every time. No state is kept, which suits many independent senders that share a key. The cost is the birthday bound: random $b$-bit nonces are likely to collide after about $2^{b/2}$ messages, which is near $2^{64}$ for 128-bit nonces and near $2^{48}$ for the 96-bit random nonces of AES-GCM.

**Counter nonces.** The sender numbers its messages 0, 1, 2 and so on. Nothing can collide, and the whole nonce space is usable. The cost is reliable state: the counter must survive crashes, restores from backup and copies of virtual machines, and it must not go back to an earlier value while the key is in use. A counter that restarts at 0 after a reboot reuses every nonce it has already used.

**Hybrid nonces.** A random prefix chosen when a connection (or a device) starts is followed by a per-message counter. The random part separates connections, the counter separates messages within one, and the state lives only as long as the connection.

TLS 1.3 (RFC 8446) uses counters, combined with a secret. During the handshake each direction of a connection derives a write key and a 12-byte write IV. Every record carries an implicit 64-bit sequence number $s$ that starts at 0; it is padded on the left with zeros to 12 bytes and XORed into the IV:

$$
\mathrm{nonce}_s = \mathrm{iv} \oplus \mathrm{pad}(s).
$$

<details><summary>Full program: TLS 1.3 record nonces</summary>

```python title="tls_nonce.py"
# The TLS 1.3 per-record nonce (RFC 8446, Section 5.3).
iv = bytes.fromhex("1f86f3a2e0c9b7d45a6c3e10")  # a made-up 12-byte write IV


def record_nonce(iv, seq):
    assert 0 <= seq < 2**64                     # the sequence number is 64 bits
    padded = seq.to_bytes(len(iv), "big")       # left-padded with zeros to 12 bytes
    return bytes(a ^ b for a, b in zip(iv, padded))


for seq in (0, 1, 2, 3, 255, 256):
    print(f"record {seq:3d}: nonce {record_nonce(iv, seq).hex()}")
nonces = {record_nonce(iv, s) for s in range(100000)}
print("distinct nonces for 100000 records:", len(nonces))
```

</details>

```text id="tls-out"
record   0: nonce 1f86f3a2e0c9b7d45a6c3e10
record   1: nonce 1f86f3a2e0c9b7d45a6c3e11
record   2: nonce 1f86f3a2e0c9b7d45a6c3e12
record   3: nonce 1f86f3a2e0c9b7d45a6c3e13
record 255: nonce 1f86f3a2e0c9b7d45a6c3eef
record 256: nonce 1f86f3a2e0c9b7d45a6c3f10
distinct nonces for 100000 records: 100000
```

Record 255 shows that the IV and the sequence number are combined by XOR, without carries: the last byte goes from 10 to ef. XOR with a fixed IV is still one to one, so different sequence numbers always give different nonces, and the IV changes from one connection to the next because the handshake mixes in fresh randomness. The sequence number is never sent. Each side counts records for itself, so a record that is replayed, dropped or reordered is processed with the wrong nonce and fails authentication, and the counter doubles as protection against replay.

## How much data one key may encrypt {#data-limits}

Even with perfect nonces, one key cannot encrypt without limit. The term $\sigma^2/2^n$ depends on the block size, and it matters most when blocks are short.

> [!EXAMPLE] 64-bit block ciphers
> DES and Triple-DES have $n = 64$. The bound stops meaning anything once $\sigma$ nears $2^{32}$ blocks, which is $2^{32} \cdot 8 = 2^{35}$ bytes, about 34 GB. A busy connection moves that much in hours. The Sweet32 attack of Bhargavan and Leurent (2016) recovered secret cookies from HTTPS and OpenVPN traffic protected by 64-bit block ciphers, by collecting the repeated ciphertext blocks that the birthday bound makes likely at this volume of traffic. This is why new designs require 128-bit blocks.

> [!EXAMPLE] A busy server with random nonces
> A service encrypts a million messages a second under one AES-GCM key, each about 1 MB, so each message is $2^{20}/16 = 2^{16}$ blocks, and the service handles roughly $2^{20} \cdot 2^{16} = 2^{36}$ blocks a second. With random 96-bit nonces, the first collision is expected near $2^{48}$ messages, about 9 years away at this rate. That sounds comfortable, but SP 800-38D allows at most $2^{32}$ encryptions with random nonces per key, which keeps the chance of any repeat below $2^{-32}$. The service reaches that cap after $2^{32}/10^6 \approx 4295$ seconds, about 72 minutes. A counter nonce has no such cap, so a server at this volume should use counters, or change keys far more often.

The cure in every case is to change keys before the bound grows. TLS 1.3 has a KeyUpdate message that moves a connection to a fresh key without a new handshake, which keeps $\sigma$ for each key, and with it $\sigma^2/2^n$, small.

<Quiz id="q4" />

## Changing a CTR ciphertext without the key {#ctr-malleability}

Everything so far has been about confidentiality: the attacker should learn nothing from the ciphertext. Nothing has stopped the attacker from changing it. A scheme is **malleable** if someone without the key can transform a ciphertext so that the result decrypts to a plaintext related to the original in a way the attacker chooses.

CTR is malleable in the simplest possible way. If the attacker XORs a value $\delta$ into ciphertext block $c_i$, the receiver computes

$$
(c_i \oplus \delta) \oplus E_k(N+i) = m_i \oplus \delta,
$$

so the plaintext changes by exactly $\delta$, bit for bit, and nothing else changes.

Suppose a bank's server receives the message `amount=100&to=Alice` encrypted under CTR. The attacker cannot read it but knows the format, so knows that bytes 7, 8 and 9 (counting from 0) hold the digits 1, 0 and 0. In ASCII the digit 1 is 0x31, 0 is 0x30 and 9 is 0x39, so the mask that turns 100 into 999 has $0x31 \oplus 0x39 = 0x08$ at byte 7, $0x30 \oplus 0x39 = 0x09$ at bytes 8 and 9, and zeros everywhere else.

![A table of five bytes of the message around the amount: the plaintext characters and their hex values, the mask, which is zero except under the three digits, and the XOR of the two, which reads 999 where the plaintext read 100.](figures/bit-flip.svg)

*Figure 3. The mask changes three digits. Bytes where the mask is zero are untouched.*

```python title="ctr_flip.py"
from ctr import ctr

key, first = bytes(range(16)), 1 << 64     # the sender's secrets
msg = b"amount=100&to=Alice"
c = ctr(key, first, msg)

# The attacker has only c, but knows the format: the amount is bytes 7, 8, 9.
delta = bytearray(len(c))
for pos, old, new in zip((7, 8, 9), b"100", b"999"):
    delta[pos] = old ^ new
forged = bytes(x ^ d for x, d in zip(c, delta))

print("mask    ", delta.hex(" "))
print("changed ", sum(a != b for a, b in zip(c, forged)), "ciphertext bytes")
print("receiver", ctr(key, first, forged))
```

```text id="ctr-flip-out"
mask     00 00 00 00 00 00 00 08 09 09 00 00 00 00 00 00 00 00 00
changed  3 ciphertext bytes
receiver b'amount=999&to=Alice'
```

The program reuses the `ctr` function from the first listing. The attacker used neither the key nor any plaintext beyond the format. Even a guess at the format is enough: if it is wrong, the result is garbled, the server probably rejects it, and the attacker tries another guess.

<Quiz id="q5" />

## Bit flipping in CBC {#cbc-malleability}

CBC is malleable too, with a twist. Decryption computes $m_i = D_k(c_i) \oplus c_{i-1}$. Flipping bit $j$ of $c_{i-1}$ therefore flips bit $j$ of $m_i$ exactly. The same change also feeds a different $c_{i-1}$ into $D_k$, so $m_{i-1}$ decrypts to unpredictable garbage. Changing the IV instead flips bits of $m_1$ and garbles nothing.

The program in the box encrypts two blocks under CBC with the toy AES, then changes four bytes of $c_1$ so that the word `user` in the second plaintext block becomes `root`, and decrypts the result.

<details><summary>Full program: flipping bits in CBC</summary>

```python title="cbc_flip.py"
from aes import expand, encrypt_block, decrypt_block

xor = lambda a, b: bytes(x ^ y for x, y in zip(a, b))
rk, iv = expand(bytes(range(16))), bytes(16)            # the sender's key and IV
m1, m2 = b"user=bob;id=4021", b"role=user;ok=yes"         # two 16-byte blocks
c1 = encrypt_block(rk, xor(m1, iv))
c2 = encrypt_block(rk, xor(m2, c1))

# The attacker knows m2 says "user" in bytes 5..8 and wants "root" there.
delta = bytes(5) + xor(b"user", b"root") + bytes(7)
c1x = xor(c1, delta)                                      # change the PREVIOUS block

p1 = xor(decrypt_block(rk, c1x), iv)
p2 = xor(decrypt_block(rk, c2), c1x)
print("block 2:", p2)
print("block 1:", p1.hex())
print("bytes of block 1 changed:", sum(a != b for a, b in zip(p1, m1)))
```

</details>

```text id="cbc-flip-out"
block 2: b'role=root;ok=yes'
block 1: 954c6ea07849894fb337139cf0303dde
bytes of block 1 changed: 15
```

Block 2 now reads `role=root`. Block 1 is garbage: 15 of its 16 bytes differ from the original, and the one that survived did so by chance. Whether the garbage stops the attack depends on the application. If block 1 is a field the server ignores, or if the attacker edits the IV and so the first block, nothing looks wrong at all. The padding-oracle attack of [the previous chapter](/ecb-cbc-and-classical-modes) is built on this same bit flipping, with the padding check telling the attacker when a guess was right.

<Quiz id="q6" />

## When integrity is missing {#missing-integrity}

An attacker who can modify ciphertexts can change amounts in transactions, insert commands into a protocol stream, turn a `role=user` field into `role=root`, or use the receiver's error messages as a decryption oracle. Three deployed systems show the pattern.

**WEP.** The first Wi-Fi security protocol encrypted each frame with RC4 and protected integrity with a CRC-32 checksum of the plaintext, appended before encryption. CRC-32 has no key, and it is linear over XOR: for messages of equal length,

$$
\mathrm{crc}(m \oplus d) = \mathrm{crc}(m) \oplus \mathrm{crc}(d) \oplus \mathrm{crc}(0).
$$

So an attacker who XORs $d$ into the encrypted message can XOR the matching correction into the encrypted checksum, and the frame still checks. Borisov, Goldberg and Wagner described these forgeries and packet injection in 2001, and in the same year Fluhrer, Mantin and Shamir showed how to recover the RC4 key itself from WEP traffic. The program in the box rewrites a payment order and repairs its checksum without the key, using the CTR keystream in place of RC4, since any keystream behaves the same way. The receiver's checksum test passes.

<details><summary>Full program: forging a WEP-style checksum</summary>

```python title="wep_crc.py"
import zlib
from ctr import ctr

crc = lambda b: zlib.crc32(b).to_bytes(4, "little")
xor = lambda a, b: bytes(x ^ y for x, y in zip(a, b))
key, first = bytes(range(16)), 7                  # any keystream behaves the same here
msg = b"PAY 0100 TO BOB."
frame = ctr(key, first, msg + crc(msg))           # WEP-style: checksum, then encrypt

# Attacker: choose a difference d, then patch the checksum using linearity:
# crc(m ^ d) = crc(m) ^ crc(d) ^ crc(zeros)
d = xor(msg, b"PAY 9900 TO EVE.")                 # needs only the known format
patch = d + xor(crc(d), crc(bytes(len(d))))
forged = xor(frame, patch)

plain = ctr(key, first, forged)
body, check = plain[:-4], plain[-4:]
print("receiver reads:", body)
print("checksum valid:", crc(body) == check)
```

```text id="wep-out"
receiver reads: b'PAY 9900 TO EVE.'
checksum valid: True
```

</details>

**SSH with CBC.** SSH's binary packet protocol encrypts a packet's length field together with its data. The receiver decrypts the first block, reads the length, and waits for that many bytes before it checks the MAC. Albrecht, Paterson and Watson showed in 2009 that an attacker who sends a chosen ciphertext block can watch when the connection fails and learn up to 32 bits of the plaintext of that block, the width of the length field. The protocol did have a MAC, but the receiver acted on the decrypted length before checking it.

**Disk encryption.** Full-disk encryption such as LUKS and BitLocker typically uses AES-XTS, which hides the data but stores no tag. Changing ciphertext bits turns a 16-byte block of a file into garbage without any error. This is an accepted trade-off: a sector has no spare room for a tag, and the threat in view is a stolen laptop, where no attacker is watching error messages. An attacker who can modify the disk and give it back is outside what such a design promises.

## Authenticated encryption {#aead}

Two different goals have been in play.

- **Confidentiality:** an adversary who sees ciphertexts gains no knowledge of the messages inside them.
- **Integrity:** the adversary cannot change a ciphertext, or make up a new one, without the receiver noticing.

IND-CPA is about the first goal only, and the sections above showed that a scheme can meet it and still let an adversary rewrite messages. **Authenticated encryption** asks for both.

> [!DEFINITION] AEAD
> Authenticated encryption with associated data consists of two algorithms. $\mathrm{Enc}(k, N, A, m)$ takes a key, a nonce, associated data $A$ and a message, and returns a ciphertext $c$ that includes a tag. $\mathrm{Dec}(k, N, A, c)$ returns the message $m$, or the symbol $\bot$ meaning "reject". A secure AEAD is IND-CPA secure and has **integrity of ciphertexts (INT-CTXT)**: an adversary that may ask for encryptions and decryptions of its choice cannot produce any new triple $(N, A, c)$ that decrypts to something other than $\bot$.

Bellare and Namprempre proved in 2000 that the two properties together give IND-CCA security, the strong notion in which the adversary may also ask for decryptions. The reason is short. By INT-CTXT, every ciphertext the adversary makes up decrypts to $\bot$, and for ciphertexts it got from the encryption oracle it already knows the plaintext. The decryption oracle therefore tells it nothing new, and without it what remains is the IND-CPA game.

**Associated data** is information that must be authenticated but cannot be encrypted, because someone needs to read it in the clear: a packet header with the addresses routers use, a record type, a protocol version, a database row number. The tag covers $A$, so changing one bit of the header makes decryption fail, while $A$ itself travels unencrypted. Binding a ciphertext to its context this way also stops an attacker from moving a valid ciphertext into a different context, for example from one database row to another.

<Quiz id="q7" />

## Three ways to combine a cipher and a MAC {#compositions}

Before dedicated AEAD modes, protocols built authenticated encryption out of an IND-CPA cipher and a MAC, with two keys $k_1$ and $k_2$. There are three ways to order them.

- **Encrypt-then-MAC (EtM):** $c = \mathrm{Enc}_{k_1}(m)$, $\tau = \mathrm{MAC}_{k_2}(c)$, send $(c, \tau)$. IPsec works this way.
- **MAC-then-encrypt (MtE):** $\tau = \mathrm{MAC}_{k_2}(m)$, $c = \mathrm{Enc}_{k_1}(m \,\|\, \tau)$, send $c$. SSL and TLS up to version 1.2 did this.
- **Encrypt-and-MAC (E&M):** $c = \mathrm{Enc}_{k_1}(m)$, $\tau = \mathrm{MAC}_{k_2}(m)$, send $(c, \tau)$. SSH does this.

![Three panels. Encrypt-then-MAC: m goes into Enc with key k1, giving c, which goes into MAC with key k2, giving the tag; both are sent. MAC-then-encrypt: m goes into MAC with key k2, then m followed by the tag goes into Enc with key k1, and only c is sent. Encrypt-and-MAC: m goes into both Enc and MAC, and c and the tag are sent.](figures/compositions.svg)

*Figure 4. The three generic compositions. Only encrypt-then-MAC computes the tag over what is actually sent.*

> [!THEOREM] Encrypt-then-MAC
> Take an IND-CPA encryption scheme and a strongly unforgeable (SUF-CMA) MAC with independent keys. Encrypting first and then tagging the ciphertext gives a scheme that is IND-CCA secure and has integrity of ciphertexts.

The reason is the one from the previous section. Any modified pair $(c', \tau')$ is a new message-tag pair for the MAC, so it fails verification, and the receiver rejects it without decrypting anything. Strong unforgeability matters here: the attacker cannot even produce a second valid tag $\tau'$ for a $c$ it has already seen, so $(c, \tau')$ is rejected too. Bellare and Namprempre gave the full analysis of all three orders in their 2000 paper (journal version 2008).

The other two orders have no guarantee that holds for every secure cipher and MAC.

- MtE must decrypt before it can check the MAC, so the receiver handles attacker-chosen plaintext before it knows the message is genuine. With CBC and PKCS#7 padding, the padding check comes before the MAC check, and the padding oracle returns. Making the two errors look identical is not enough either: AlFardan and Paterson's Lucky Thirteen attack (2013) recovered TLS plaintext from small timing differences between them.
- E&M computes the MAC on the plaintext, and a MAC is not designed to hide its input. A deterministic MAC such as HMAC gives equal tags for equal messages, so an eavesdropper sees when a message repeats even though the encryption hides it, and a MAC that leaks bits of its input would leak plaintext directly.

| Composition | Example protocol | Guarantee for any secure parts | In a new design |
|---|---|---|---|
| Encrypt-then-MAC | IPsec | IND-CCA and INT-CTXT | Use it |
| MAC-then-encrypt | SSL, TLS up to 1.2 | None; padding oracles | Do not use |
| Encrypt-and-MAC | SSH | None; the tag can leak | Do not use |

Having no general guarantee does not mean that every combination breaks. Krawczyk showed in 2001 that MtE with CBC or a stream cipher is secure in theory, but the proof depends on the cipher and is easy to lose in an implementation, as Lucky Thirteen showed. Encrypt-then-MAC is the only order that is secure in general. AES-GCM and ChaCha20-Poly1305 follow the same order inside one algorithm: they encrypt with a counter keystream and then compute the tag over the associated data and the ciphertext.

HMAC-SHA-256 is a MAC built from the hash function SHA-256; here it is a black box that turns a key and a message into a 32-byte tag, and a later chapter explains how it works. The program below builds encrypt-then-MAC from the CTR function and HMAC-SHA-256 from Python's standard library. The tag covers the length of the associated data, the associated data, the nonce and the ciphertext, encoded so that no two different inputs produce the same byte string.

```python title="etm.py"
import hashlib, hmac
from ctr import ctr
master = bytes(range(32))
k_enc = hmac.new(master, b"enc", hashlib.sha256).digest()[:16]   # two independent keys
k_mac = hmac.new(master, b"mac", hashlib.sha256).digest()        # (real code uses a KDF)

def tag(nonce, ad, c):                                           # MAC over everything sent
    data = len(ad).to_bytes(8, "big") + ad + nonce + c
    return hmac.new(k_mac, data, hashlib.sha256).digest()

def seal(nonce, ad, m):                                          # nonce: 12 bytes, never reused
    c = ctr(k_enc, int.from_bytes(nonce, "big") << 32 | 1, m)
    return c + tag(nonce, ad, c)

def open_(nonce, ad, sealed):                                    # plaintext, or None
    c, t = sealed[:-32], sealed[-32:]
    if not hmac.compare_digest(t, tag(nonce, ad, c)):
        return None                                              # rejected before decrypting
    return ctr(k_enc, int.from_bytes(nonce, "big") << 32 | 1, c)

n, ad = bytes(11) + b"\x01", b"to:bank;v=1"
s = seal(n, ad, b"amount=100&to=Alice")
print("genuine   :", open_(n, ad, s))
print("bit flip  :", open_(n, ad, s[:7] + bytes([s[7] ^ 0x08]) + s[8:]))  # the CTR attack
print("new header:", open_(n, b"to:shop;v=1", s))
```

```text id="etm-out"
genuine   : b'amount=100&to=Alice'
bit flip  : None
new header: None
```

The change from the CTR attack now gets `None`, and so does moving the ciphertext under a different header. In both cases the receiver rejected the message before it decrypted a single byte. The comparison uses `hmac.compare_digest`, which takes the same time wherever the first differing byte is, so the check does not reveal how close a forgery came.

<Quiz id="q8" />

## Keys and interfaces for authenticated encryption {#aead-api}

**Independent keys.** The program derived $k_1$ and $k_2$ from one master key with a key derivation function (KDF), a function that turns one secret and a label into independent-looking keys, so $k_1 = \mathrm{KDF}(k, \text{enc})$ and $k_2 = \mathrm{KDF}(k, \text{mac})$. Using one key for both jobs leaves the composition theorem without its assumption of independent keys, and some combinations break outright. A dedicated AEAD takes a single key and derives what it needs inside: GCM computes its hash key as $H = E_k(0^{128})$, and ChaCha20-Poly1305 computes a fresh Poly1305 key pair $(r, s)$ for each nonce, as the next chapter shows.

**One pass instead of two.** Encrypt-then-MAC reads the data twice, once for each primitive. Rogaway's OCB mode encrypts and authenticates with about one block-cipher call per block plus a small constant, so it can be faster than GCM, but its patents held back adoption until Rogaway gave them up in 2021.

> [!DEEPER] Going deeper: which OCB
> OCB comes in three versions. The one in Rogaway's 2004 paper, OCB2, was broken in 2019 by Inoue, Iwata, Minematsu and Poettering, who found forgeries and then plaintext recovery. OCB1 and OCB3 are unaffected, and OCB3 is the version specified in RFC 7253. OCB2 shows how long a small gap in a published proof can survive: this one went unnoticed for well over a decade.

**Interface rules.** A good AEAD interface, which the next two chapters' algorithms follow:

1. takes one key and derives any internal keys itself;
2. decrypts atomically, returning the whole verified plaintext or an error, and releasing no plaintext before the tag is checked;
3. takes the nonce as an explicit argument, so the caller can see that uniqueness is its responsibility;
4. treats the ciphertext with its tag as one opaque value, so the caller cannot forget to send or to check the tag.

The `seal` and `open_` functions above follow all four rules. Rule 2 is the one most often broken: a streaming decryptor that hands out plaintext as it goes lets the application act on data that turns out, at the end, to be forged.

## A last exercise {#last-exercise}

A logging service encrypts each log record with AES-CTR under a key $k$ and appends HMAC-SHA-256 of the plaintext record, also under $k$. The nonce is a 64-bit record counter, kept in memory and starting at 0 when the service starts, followed by a 64-bit block counter. On reading, the service decrypts the record, then checks the HMAC. Find the problems and fix the design.

> [!SOLUTION] Show solution
> 1. **The order is encrypt-and-MAC.** The tag is computed on the plaintext, so two identical log lines get identical tags and an eavesdropper sees the repeats. Reading decrypts before verifying, so forged records are processed before they are rejected. Fix: encrypt-then-MAC, with the tag over the nonce, any header and the ciphertext, verified before any decryption.
> 2. **One key does both jobs.** Fix: derive $k_1 = \mathrm{KDF}(k, \text{enc})$ and $k_2 = \mathrm{KDF}(k, \text{mac})$, or use an AEAD that takes one key.
> 3. **The record counter resets on restart.** After every restart the service reuses nonce 0, 1, 2 and so on, and the XOR of two records with the same nonce is the XOR of their plaintexts. Fix: store the counter durably (for example, reserve blocks of a million values and write the reservation to disk before using it), or derive a fresh key for every run of the service from the master key and a random run identifier, so that a counter starting again at 0 is harmless.
> 4. **The layout itself is fine.** A 64-bit block counter allows records far longer than any log line, and a 64-bit record counter that never repeats gives $2^{64}$ distinct nonces, so once the counter survives restarts the data limit comes from $\sigma^2/2^{128}$ alone.

The next chapter, [AES-GCM and ChaCha20-Poly1305](/aes-gcm-and-chacha20-poly1305), builds every fix from this exercise into a single algorithm: a counter keystream, a fast polynomial MAC over the associated data and the ciphertext, and one key with an explicit nonce.
