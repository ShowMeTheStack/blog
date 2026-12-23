---
title: "Cipher Modes for Memory and Storage: CTR, XTS and GCM, and What Nonce Reuse Does"
slug: "cipher-modes-for-memory-and-storage"
date: "2026-12-23"
updated: "2026-12-23"
description: "How a 16-byte block cipher becomes an encryption engine for disks and memory: ECB and why it fails, counter mode, tweakable block ciphers and XTS, GCM and its polynomial tag, what a repeated nonce gives away, and how to choose a mode for memory."
tags: [hardware-security, cryptography, block-cipher-modes, ctr, xts, gcm, ghash, nonce-reuse, memory-encryption]
series: "hardware-security"
series_order: 20
teaches: [hws-ctr-mode, hws-xts-mode, hws-gcm-and-ghash, hws-tweakable-block-cipher, hws-nonce-reuse-consequences, hws-mode-choice-for-memory]
mentions: [hws-nonce-and-iv, hws-aes-round-structure]
prerequisites: [aes-inside-out]
merged_from: []
---

AES encrypts one 16-byte block. A disk sector holds 512 bytes or more, a cache line 64, and a memory module billions of bytes, so every encryption engine needs a rule for applying the block cipher to more data than one block. That rule is the **mode of operation**, and the mode decides what an observer still learns from the ciphertext, whether tampering is noticed, which extra values the engine must store, and how many cycles a read costs.

This chapter builds four modes on the reference AES from [AES inside out](/aes-inside-out#reference) and checks each one against its standard's published example. Electronic codebook (ECB) shows why some mode is needed. Counter mode (CTR) is the basis of authenticated memory engines, XTS is the mode of disk encryption and of the memory encryption in current Intel and AMD processors, and GCM adds an authentication tag to counter mode. For CTR and GCM the chapter also shows what happens when the one input that must never repeat does repeat.

**Prerequisites:** [AES inside out](/aes-inside-out) for the block cipher itself, and [Cryptography essentials](/crypto-essentials-for-hardware-security) for [nonces and IVs](/crypto-essentials-for-hardware-security#nonces), [IND-CPA security](/crypto-essentials-for-hardware-security#ind-cpa) and [why encryption alone does not stop tampering](/crypto-essentials-for-hardware-security#integrity).

## ECB: the same block always gives the same ciphertext {#ecb}

The simplest mode encrypts each block on its own: $C_j = E_K(P_j)$ for every 16-byte block $P_j$, and decryption applies the inverse cipher to each block. NIST's recommendation for block cipher modes, SP 800-38A, calls it the electronic codebook mode because under one key it works like a codebook, in which every plaintext block has one fixed ciphertext block.

That property is also the weakness. Equal plaintext blocks give equal ciphertext blocks, anywhere in the data and at any time, so the pattern of repeats survives encryption. The classic demonstration encrypts a picture. In Figure 1 each cell of a 16 by 10 picture is one block of 16 equal bytes, light or dark. The picture has 160 blocks but only 2 distinct ones, so its ECB encryption also has exactly 2 distinct ciphertext blocks, and the padlock is still there in two new colours. Counter mode, the subject of the next section, gives 160 distinct blocks under the same key, and the picture disappears.

![Three panels of 16 by 10 cells. Left, the plaintext: a dark padlock on a light background, each cell one 16-byte block of equal bytes. Middle, the same picture encrypted with ECB: every light block became the same ciphertext block and every dark block another, so the padlock is still plain to see in two new colours. Right, the same picture encrypted in counter mode: every cell has its own colour and no shape remains.](figures/ecb-picture.svg)

*Figure 1. A block picture under ECB and under counter mode, with the same AES key. Each cell is coloured by the first three bytes of its ciphertext block.*

<details><summary>Full program</summary>

```python title="ecb_picture.py"
# A picture made of 16-byte blocks, encrypted with ECB and with CTR under the same key.
# Each cell of the 16 x 10 picture is one block of 16 equal bytes; the program counts the distinct
# ciphertext blocks and draws ecb-picture.svg, colouring each cell by the first three bytes of its block.
from modes import ctr, ecb

ART = ["......####......",
       ".....#....#.....",
       ".....#....#.....",
       "...##########...",
       "...##########...",
       "...####..####...",
       "...#####.####...",
       "...##########...",
       "...##########...",
       "................"]
LIGHT, DARK = bytes([0xEE]) * 16, bytes([0x33]) * 16
plain = b"".join(DARK if ch == "#" else LIGHT for row in ART for ch in row)
key = bytes.fromhex("000102030405060708090a0b0c0d0e0f")
panels = [("Plaintext", plain), ("ECB", ecb(key, plain)), ("CTR", ctr(key, 2**64, plain))]

for name, data in panels:
    blocks = [data[j:j + 16] for j in range(0, len(data), 16)]
    print(f"{name:9s} blocks {len(blocks)}, distinct {len(set(blocks))}")

W, H, CELL, GAP, X0, Y0 = 560, 160, 10, 25, 15, 12
svg = [f'<svg xmlns="http://www.w3.org/2000/svg" viewBox="0 0 {W} {H}" font-family="Helvetica, Arial, sans-serif">',
       "<title>A block picture under ECB and under CTR</title>",
       "<desc>Three panels of 16 by 10 cells. Left, the plaintext: a dark padlock on a light background, each cell"
       " one 16-byte block of equal bytes. Middle, the same picture encrypted with ECB: every light block became"
       " the same ciphertext block and every dark block another, so the padlock is still plain to see in two new"
       " colours. Right, the same picture encrypted in counter mode: every cell has its own colour and no shape"
       " remains.</desc>",
       f'<rect x="0" y="0" width="{W}" height="{H}" fill="#ffffff"/>']
for k, (name, data) in enumerate(panels):
    px = X0 + k * (16 * CELL + GAP)
    for i in range(160):
        b = data[16 * i:16 * i + 3]
        x, y = px + CELL * (i % 16), Y0 + CELL * (i // 16)
        svg.append(f'<rect x="{x}" y="{y}" width="{CELL}" height="{CELL}" fill="#{b.hex()}"/>')
    svg.append(f'<rect x="{px}" y="{Y0}" width="{16 * CELL}" height="{10 * CELL}" fill="none" stroke="#555555"/>')
for k, (name, _) in enumerate(panels):
    cx = X0 + k * (16 * CELL + GAP) + 8 * CELL
    svg.append(f'<text x="{cx}" y="{Y0 + 10 * CELL + 30}" font-size="18" text-anchor="middle" fill="#222222">{name}</text>')
svg.append("</svg>")
open("ecb-picture.svg", "w").write("\n".join(svg) + "\n")
```

```text id="ecb-out"
Plaintext blocks 160, distinct 2
ECB       blocks 160, distinct 2
CTR       blocks 160, distinct 160
```

</details>

Memory makes the leak worse than pictures do. Most of a running system's memory holds zero-filled pages, repeated headers, pointers and small integers, and under ECB every one of those 16-byte values maps to one fixed ciphertext that an attacker with a bus probe can learn to recognise. Because ECB is a fixed function of the plaintext, it also fails [the IND-CPA game](/crypto-essentials-for-hardware-security#ind-cpa) with a single query: the attacker asks for the encryption of a block and compares it with the challenge. Every mode below breaks this link between equal plaintexts and equal ciphertexts by mixing in a second input, a counter, a position or a nonce.

<Quiz id="q1" />

## Counter mode {#ctr}

Counter mode turns the block cipher into a keystream generator. The engine encrypts a sequence of **counter blocks** $T_1, T_2, \dots$ and XORs the resulting **pads** with the data:

$$
\begin{aligned}
O_j &= E_K(T_j),\\
C_j &= P_j \oplus O_j,\\
P_j &= C_j \oplus O_j .
\end{aligned}
$$

Decryption is the same operation as encryption, so the hardware needs only the forward direction of AES and never the inverse cipher, which saves area. If the last block is partial, only the leading bytes of its pad are used and the rest is discarded, so the ciphertext is exactly as long as the plaintext.

![Three columns, one per block. Each counter block T1, T2, T3 goes through AES with key K to give a pad O1, O2, O3; each pad is XORed with the plaintext block P1, P2, P3 to give the ciphertext block C1, C2, C3. The columns do not depend on each other.](figures/ctr-flow.svg)

*Figure 2. Counter mode. Each block needs only its own counter block, so blocks can be processed in any order and the pads can be computed before the data exists.*

Figure 2 shows three properties that the standard states and that matter for hardware:

- **Parallel.** The cipher calls for different blocks do not depend on each other, so an engine with several AES pipelines encrypts several blocks at once.
- **Random access.** Any block can be decrypted alone if its counter block is known. A memory engine can read any line without touching its neighbours.
- **Precomputation.** The pads can be computed before the plaintext or ciphertext arrives. When the CPU misses in its cache, the engine can start AES on the counter block while the DRAM read is still in flight, and the only work left when the data arrives is one XOR.

The price is a single hard rule, which the standard states for all messages together: under one key, every counter block ever used must be different from every other. Within one message the counter blocks are made distinct by an incrementing function. The standard one treats the low $m$ bits of the block as an integer and adds 1 modulo $2^m$. The values of the starting blocks must then keep different messages apart. A memory engine builds its counter blocks from the line's address and a per-line version number that grows on every write, as the [nonce section](/crypto-essentials-for-hardware-security#nonces) of the essentials chapter describes; the address separates lines, and the version separates successive writes to one line.

The program below implements counter mode with the reference AES and runs the standard's example F.5.1: AES-128 with key `2b7e1516...09cf4f3c` and first counter block `f0f1f2f3...fcfdfeff`.

```python title="ctr.py"
# CTR mode with the reference AES, checked against NIST SP 800-38A example F.5.1.
from aes_ref import encrypt


def ctr(key, counter0, data):          # encryption and decryption are the same operation
    out = b""
    for j in range(0, len(data), 16):
        block = ((counter0 + j // 16) % 2**128).to_bytes(16, "big")
        pad = encrypt(block, key)      # depends only on the key and the counter block
        out += bytes(a ^ b for a, b in zip(data[j:j + 16], pad))
    return out


key = bytes.fromhex("2b7e151628aed2a6abf7158809cf4f3c")
t1 = int("f0f1f2f3f4f5f6f7f8f9fafbfcfdfeff", 16)
p = bytes.fromhex("6bc1bee22e409f96e93d7e117393172a"
                  "ae2d8a571e03ac9c9eb76fac45af8e51")
c = ctr(key, t1, p)
print("O1", encrypt(t1.to_bytes(16, "big"), key).hex())
for j in range(2):
    print(f"T{j + 1}", (t1 + j).to_bytes(16, "big").hex())
    print(f"C{j + 1}", c[16 * j:16 * j + 16].hex())
print("decrypts back:", ctr(key, t1, c) == p)
print("first 5 bytes alone:", ctr(key, t1, p[:5]).hex())
```

```text id="ctr-out"
O1 ec8cdf7398607cb0f2d21675ea9ea1e4
T1 f0f1f2f3f4f5f6f7f8f9fafbfcfdfeff
C1 874d6191b620e3261bef6864990db6ce
T2 f0f1f2f3f4f5f6f7f8f9fafbfcfdff00
C2 9806f66b7970fdff8617187bb9fffdff
decrypts back: True
first 5 bytes alone: 874d6191b6
```

Both ciphertext blocks and the pad $O_1$ are the values printed in the standard. The first bytes show the XOR at work: plaintext byte `6b` XOR pad byte `ec` gives `87`, and `c1` XOR `8c` gives `4d`. The second counter block shows the increment carrying: adding 1 to a block ending in `feff` gives one ending in `ff00`. The last line encrypts only the first 5 plaintext bytes and gets the first 5 bytes of $C_1$, the partial-block rule.

Counter mode gives confidentiality and nothing else. Flipping a bit of $C_j$ flips the same bit of $P_j$ after decryption, which is the [malleability](/crypto-essentials-for-hardware-security#integrity) the essentials chapter exploits to turn `user` into `root`. A memory engine that uses counter mode therefore also stores a tag per line, and the versions must be protected against rollback, the subject of [memory integrity and replay protection](/memory-integrity-and-replay-protection).

<Quiz id="q2" />

## A repeated counter block {#ctr-reuse}

Hardware repeats counter blocks more easily than software does. A version counter kept in volatile registers restarts at zero after a reset while the key survives in fuses; a write path skips the increment because of a bug or an injected fault; an old flash image restores old versions; two engines are given the same key and overlapping address ranges. Each of these hands an observer two ciphertexts made with the same pad.

The pad then cancels. With one counter block and pad $O$:

$$
C_1 \oplus C_2 = (P_1 \oplus O) \oplus (P_2 \oplus O) = P_1 \oplus P_2 .
$$

The XOR of the ciphertexts is the XOR of the plaintexts, and the key is no longer involved. The standard spells out the consequence in its appendix on counter blocks: if any plaintext block encrypted under a repeated counter block is known, the pad follows from its ciphertext, and every other block encrypted under that counter block can be read.

The program reuses the pad of example F.5.1. The first plaintext is the standard's block, which the attacker is assumed to know; the second is a secret 16-byte message.

```python title="nonce_reuse.py"
# Two messages encrypted under the same counter block: the pad cancels.
from aes_ref import encrypt


def xor(a, b):
    return bytes(x ^ y for x, y in zip(a, b))


key = bytes.fromhex("2b7e151628aed2a6abf7158809cf4f3c")
t1 = bytes.fromhex("f0f1f2f3f4f5f6f7f8f9fafbfcfdfeff")
pad = encrypt(t1, key)                 # the engine forgot to move the counter on

p1 = bytes.fromhex("6bc1bee22e409f96e93d7e117393172a")   # known to the attacker
p2 = b"Hello, attacker!"                                   # the secret
c1, c2 = xor(p1, pad), xor(p2, pad)
print("C2        ", c2.hex())
print("C1 xor C2 ", xor(c1, c2).hex())
print("P1 xor P2 ", xor(p1, p2).hex())
print("recovered ", xor(xor(c1, c2), p1))                 # no key needed

a, b = b"PAY 100 TO BOB  ", b"PAY 900 TO BOB  "
d = xor(xor(a, pad), xor(b, pad))
print("two records", d.hex(), "differ at byte", [i for i, x in enumerate(d) if x])
```

```text id="reuse-out"
C2         a4e9b31ff74c5cd186a6771681fbd3c5
C1 xor C2  23a4d28e416cbff79d491f7218f6650b
P1 xor P2  23a4d28e416cbff79d491f7218f6650b
recovered  b'Hello, attacker!'
two records 00000000080000000000000000000000 differ at byte [4]
```

Figure 3 follows the first four bytes. The secret begins with `Hell`, the bytes `48 65 6c 6c`; under the pad bytes `ec 8c df 73` they encrypt to `a4 e9 b3 1f`. The XOR with $C_1$ is `23 a4 d2 8e`, the same as $P_1 \oplus P_2$, and XORing it with the known $P_1$ returns the secret.

![Six rows of four bytes, the first four bytes of each value: the known plaintext P1, the secret P2 (the text Hell), the pad O1, the ciphertexts C1 = P1 xor O1 and C2 = P2 xor O1, and C1 xor C2, which equals P1 xor P2 because the pad has cancelled](figures/ctr-reuse.svg)

*Figure 3. A repeated counter block. The pad appears in both ciphertexts and cancels in their XOR.*

The last line of the output shows that the attacker learns something even when neither plaintext is known. Two payment records encrypted under the same counter block give an XOR that is zero everywhere except at byte 4, where it is `08`, the XOR of the characters `1` (`0x31`) and `9` (`0x39`). The attacker sees which bytes changed and by which bit pattern. For text, guessing a likely word at one position and checking that the other plaintext then reads sensibly (known as crib dragging) usually recovers both messages, and with many messages under one pad the statistics of the language finish the job.

The defences follow from the causes: versions in non-volatile or tree-protected storage so they never go back, a new key at every boot so a reset cannot repeat a pad, a re-key before any counter wraps, and key separation between engines.

<Quiz id="q3" />

## Tweakable block ciphers {#tweakable}

Counter mode needs a stored version for every line, because the pad must change on every write. A disk cannot afford that: a sector of 512 bytes must stay 512 bytes, with no room for a nonce or a tag beside it. A different idea fits there. Instead of changing the input on every write, make the cipher itself depend on the position of the data.

> [!DEFINITION] Tweakable block cipher
> A **tweakable block cipher** $\tilde{E}_K(T, P)$ takes a key $K$, a public **tweak** $T$ and a block $P$. For each key and tweak it is a permutation of the blocks, and for a secret key the permutations for different tweaks look independent of each other, even to an attacker who chooses the tweaks.

Liskov, Rivest and Wagner introduced the notion in 2002 (CRYPTO). The tweak plays the role of a position, so the same plaintext at two positions gives unrelated ciphertexts, but the tweak does not have to be secret or stored: an engine always knows which sector or which physical address it is writing.

In 2004 Rogaway showed how to build a fast tweakable block cipher from an ordinary one (ASIACRYPT). His construction, XEX (XOR, encrypt, XOR), whitens the block with a mask $\Delta$ before and after the cipher:

$$
\Delta = E_K(N) \cdot \alpha^{j}, \qquad C = E_K(P \oplus \Delta) \oplus \Delta .
$$

Here $N$ names a large unit of data, such as a sector, and $j$ is the index of the block inside it. The product is taken in the field $\mathrm{GF}(2^{128})$ and $\alpha$ is the field element $x$. The cost is the point of the design. The cipher call $E_K(N)$ is made once per unit, and moving from block $j$ to block $j + 1$ multiplies the mask by $\alpha$, which is a one-bit shift and a conditional XOR with a constant. Each block therefore costs one AES call and a few XORs.

## XTS for disks and memory {#xts}

XTS-AES (XEX-based tweaked codebook mode with ciphertext stealing) was specified by the IEEE in its standard 1619-2007 for data on storage devices that are divided into fixed-length **data units**, such as sectors. NIST approved it in SP 800-38E (2010) with one extra requirement: a data unit may hold at most $2^{20}$ AES blocks. XTS is Rogaway's XEX with two changes. The mask comes from a second key, and a method called ciphertext stealing handles data units whose length is not a multiple of 16 bytes.

> [!DEFINITION] XTS-AES
> The key is a pair $(K_1, K_2)$ of AES keys, so XTS-AES-128 has a 256-bit key. For data unit number $i$ (written as a 16-byte little-endian integer) and block $j$ inside the unit,
>
> $$
> \begin{aligned}
> T_j &= E_{K_2}(i) \cdot \alpha^{j},\\
> C_j &= E_{K_1}(P_j \oplus T_j) \oplus T_j .
> \end{aligned}
> $$
>
> Multiplication is in $\mathrm{GF}(2^{128})$ modulo $x^{128} + x^7 + x^2 + x + 1$.

![Top right, the data unit number i is encrypted with AES under the second key K2 to give the tweak T0. T0 is XORed into plaintext block P0 before AES under key K1 and again after it, giving C0. Multiplying T0 by alpha gives T1, which is used the same way for block P1 to give C1. The formula at the bottom reads C = AES(K1, P xor T) xor T.](figures/xts-tweak.svg)

*Figure 4. XTS on a data unit of two blocks. The tweak is encrypted once per unit and then multiplied by α for each block.*

**Multiplying by α.** The tweak is read as a 128-bit integer in little-endian byte order, so its lowest-order bit is bit 0 of byte 0. Multiplying by $x$ shifts every bit up one place. If the top bit falls off, the reduction rule $x^{128} = x^7 + x^2 + x + 1$ adds it back as the byte `0x87` XORed into byte 0, since $x^7 + x^2 + x + 1$ is the bit pattern 10000111. With friendly numbers: a tweak whose byte 0 is `0x01` and whose other bytes are zero becomes `0x02`. A tweak whose byte 15 is `0x80` and whose other bytes are zero loses its top bit and becomes the tweak whose byte 0 is `0x87`.

The program implements XTS for whole blocks and runs test vector 2 of IEEE 1619: $K_1$ is 16 bytes of `0x11`, $K_2$ is 16 bytes of `0x22`, the data unit number is `0x3333333333` and the data unit is 32 bytes of `0x44`.

```python title="xts.py"
# XTS-AES-128 on one 32-byte data unit, checked against IEEE 1619 test vector 2.
from aes_ref import decrypt, encrypt


def xor(a, b):
    return bytes(x ^ y for x, y in zip(a, b))


def times_alpha(t):                    # multiply the tweak by x in GF(2^128)
    n = int.from_bytes(t, "little") << 1
    if n >> 128:                       # x^128 = x^7 + x^2 + x + 1
        n ^= (1 << 128) | 0x87
    return n.to_bytes(16, "little")


def xts(k1, k2, unit, data, f=encrypt):    # whole blocks only; f=decrypt decrypts
    t, out = encrypt(unit.to_bytes(16, "little"), k2), b""
    for j in range(0, len(data), 16):
        out += xor(f(xor(data[j:j + 16], t), k1), t)    # C = E(P xor T) xor T
        t = times_alpha(t)
    return out


k1, k2, p = bytes([0x11]) * 16, bytes([0x22]) * 16, bytes([0x44]) * 32
c = xts(k1, k2, 0x3333333333, p)
print("C0", c[:16].hex())
print("C1", c[16:].hex())
print("next unit C0", xts(k1, k2, 0x3333333333 + 1, p)[:16].hex())
bad = bytes([c[0] ^ 1]) + c[1:]        # flip one ciphertext bit
q = xts(k1, k2, 0x3333333333, bad, decrypt)
print("bytes changed:", sum(x != y for x, y in zip(q[:16], p[:16])), "and",
      sum(x != y for x, y in zip(q[16:], p[16:])))
```

```text id="xts-out"
C0 c454185e6a16936e39334038acef838b
C1 fb186fff7480adc4289382ecd6d394f0
next unit C0 dae1d6e7c0f4f4d2fe3bcf24d1f7945b
bytes changed: 16 and 0
```

The two ciphertext blocks are the standard's. The two plaintext blocks are equal, yet $C_0$ and $C_1$ are unrelated, because $T_1 = T_0 \cdot \alpha$ differs from $T_0$. Encrypting the same data as the next data unit gives a third unrelated block. Within a data unit and across data units, equal plaintexts no longer show. The last output line belongs to the next section.

**Ciphertext stealing.** Take a data unit of 25 bytes: one full block $P_0$ and a partial block $P_1$ of $b = 9$ bytes. XTS first encrypts $P_0$ with tweak $T_0$ as usual, giving 16 bytes $CC$. The first 9 bytes of $CC$ become the final, partial ciphertext $C_1$. The other 7 bytes of $CC$ are appended to the 9 bytes of $P_1$ to make a full block, which is encrypted with tweak $T_1$ and stored as $C_0$. The ciphertext $C_0 \| C_1$ is $16 + 9 = 25$ bytes, exactly as long as the plaintext, with no padding. Decryption works backwards: it decrypts $C_0$ with $T_1$ first, which returns the 9 plaintext bytes of $P_1$ and the 7 stolen bytes, and those 7 bytes complete $CC$, which then decrypts with $T_0$ to $P_0$. NIST's validation vectors for XTS include 25-byte data units like this one. The functions `xts_encrypt` and `xts_decrypt` in the full program of the GCM section implement these steps.

**XTS in memory.** Intel's Total Memory Encryption encrypts all data on the external memory bus with AES-XTS, using 128-bit keys in the first specification and 128-bit or 256-bit keys on later processors. The keys are generated by a random number generator inside the processor and are never visible to software. AMD's first memory encryption engines used AES with a 128-bit key "in a mode which utilizes an additional physical address-based tweak" against attacks that move ciphertext blocks around. Since the fourth-generation EPYC processors (Zen 4), AMD documents AES-XTS with 128-bit or 256-bit keys. For memory the data unit is a cache line and the tweak comes from its physical address. The engine stores nothing extra and the line keeps its size, which is why the first generation of server memory encryption chose this kind of mode. [Memory encryption engines](/memory-encryption-engines-confidentiality) covers where the engine sits and what it costs in latency.

<Quiz id="q4" />

## What XTS leaves open {#xts-limits}

SP 800-38E states plainly that XTS provides confidentiality and no authentication, because its designers wanted encryption without data expansion and so had no room for a tag. Three gaps follow, and each has been used against real systems.

**Tampering goes unnoticed.** The end of the program flipped one bit of $C_0$ and decrypted the unit, and the last output line counts the changed bytes in each block. All 16 bytes of the first plaintext block changed, and the second block came back intact. Unlike counter mode, the attacker cannot choose the change, because the flipped bit passes through AES and scrambles the whole block, so XTS resists precise manipulation better than other confidentiality-only modes, as SP 800-38E notes. The engine still accepts the garbage. Overwriting a pointer or a permission field with random bits can be enough for an attack, and the attacker can also restore any earlier ciphertext of the same block, which decrypts correctly.

**Replay works.** The tweak depends only on the position, so an old ciphertext copied back to the same address decrypts to the old plaintext. Moving a line to another address fails, because the tweak changes and the result is garbage, but rolling a line back in time is undetectable without stored versions.

**Equal data at the same address gives equal ciphertext.** XTS is deterministic for a fixed key and tweak. An attacker who watches one address over time sees exactly when its contents return to a value they held before, and can build a dictionary from ciphertexts to known values. In 2021 Li, Zhang, Wang, Li and Cheng showed this "ciphertext side channel" on AMD's encrypted virtual machines (CipherLeaks, USENIX Security). A malicious hypervisor read the ciphertext of the save area where the processor stores a virtual machine's registers on every exit. By matching ciphertexts of known register values it inferred the guest's execution state and recovered keys from constant-time RSA and ECDSA code in OpenSSL. Deterministic encryption is also not IND-CPA secure, which is the formal name for the same weakness. [Confidential VMs with AMD SEV](/confidential-vms-amd-sev) follows that attack and AMD's response.

> [!DEEPER] Going deeper
> The first generation of AMD's engine shows why the tweak must depend on a secret. In 2017 Du, Ying, Ma, Mai, Wang, Liu and Fang analysed it on a desktop processor with memory encryption ("Secure Encrypted Virtualization is Unsecure", arXiv). They found that the address tweak was a linear function of the physical address, combined with the plaintext before AES and independent of any key. For any two addresses they could therefore compute which relation between two plaintexts makes the ciphertexts equal, and they used this, together with the missing integrity protection, to design a chosen-plaintext attack that gained root privilege in a protected virtual machine. Their recommendation was to derive the tweak with a secret key, as $E_{K_2}(i)$ does in XTS.

<Quiz id="q5" />

## GCM: counter mode with a polynomial tag {#gcm}

Galois/Counter Mode, designed by McGrew and Viega and standardised as NIST SP 800-38D (2007), is one of the most widely deployed authenticated encryption modes. It encrypts in counter mode and computes a tag with a polynomial hash, GHASH, over a binary field. Both halves use only the forward AES and parallelise well, which is why it fits high-throughput hardware.

**The pieces.** For key $K$ and a 96-bit IV, the length the standard recommends:

- The **hash subkey** is $H = E_K(0^{128})$, AES of the all-zero block.
- The **pre-counter block** is $J_0 = \mathrm{IV} \,\|\, 0^{31} \,\|\, 1$. Its encryption $E_K(J_0)$ will mask the tag.
- The plaintext is encrypted in counter mode starting from $J_1 = J_0 + 1$, incrementing the low 32 bits.
- GHASH runs over the additional authenticated data $A$ (data that is authenticated but not encrypted, such as a header or an address), the ciphertext $C$, both padded to whole blocks, and a final length block $L$ holding the bit lengths of $A$ and $C$. With these blocks written $X_1, \dots, X_m$, it computes $Y_0 = 0$ and $Y_i = (Y_{i-1} \oplus X_i) \cdot H$, and $S = Y_m$.
- The tag is $T = S \oplus E_K(J_0)$, truncated to $t$ bits if a shorter tag is used.

![Left, the pre-counter block J0 goes through AES with key K to give the tag mask. Right, the next counter block J1 goes through AES with key K to give a pad, which is XORed with the plaintext block P1 to give C1. C1 is multiplied by H; the result is XORed with the length block L and multiplied by H again, giving S. S XORed with the mask is the tag T. H is AES of the zero block under K.](figures/gcm-structure.svg)

*Figure 5. GCM on a message of one block with no associated data. Encryption is counter mode; the tag is a polynomial in H, masked by the encryption of J0.*

**The tag is a polynomial.** Unrolling the recurrence gives

$$
S = X_1 H^{m} \oplus X_2 H^{m-1} \oplus \cdots \oplus X_m H ,
$$

the polynomial with the data blocks as coefficients, evaluated at the secret point $H$. For a message of one ciphertext block and no associated data, $m = 2$ and $T = C_1 H^2 \oplus L H \oplus E_K(J_0)$. This is a [Carter-Wegman MAC](/hashes-macs-and-lightweight-aead#carter-wegman): a hash that is weak on its own (two messages collide only if $H$ is a root of their difference polynomial) made safe by a one-time mask.

**The field.** GHASH works in $\mathrm{GF}(2^{128})$ modulo $x^{128} + x^7 + x^2 + x + 1$, the polynomial XTS uses, but with the bits of each block in reflected order: the first bit of a block is the coefficient of $x^0$. In that order the reduction constant becomes the bit string $R = 11100001 \,\|\, 0^{120}$ of SP 800-38D. Addition is XOR, and a product needs 128 shift-and-conditional-XOR steps in the simplest circuit. Hardware uses Karatsuba-style multipliers that finish a product in one or a few cycles, and computes $H^2, H^3, H^4$ in advance so that four blocks can be absorbed per step in parallel.

The chapter's model implements GHASH and GCM from these definitions and reproduces the designers' test cases, among them test case 2: an all-zero key, IV and plaintext block give the ciphertext block `0388dace...b2fe78` and the tag `ab6e47d4...57bddf`.

<details><summary>Full program</summary>

```python title="modes.py"
"""ECB, CTR, XTS and GCM built on the reference AES (aes_ref.py), written to be read, not to be fast.

Blocks are 16-byte strings. GCM field elements are Python integers holding the 128-bit block read big-endian, so
bit 127 of the integer is the first bit of the block, which GCM calls x^0 (its bit order is reflected).
"""
from aes_ref import encrypt, decrypt


def xor(a, b):
    return bytes(x ^ y for x, y in zip(a, b))


# ------------------------------------------------------------------ ECB and CTR
def ecb(key, data):                          # each 16-byte block on its own
    return b"".join(encrypt(data[j:j + 16], key) for j in range(0, len(data), 16))


def ctr(key, counter0, data):                # counter blocks counter0, counter0 + 1, ...; a partial last block is fine
    out = b""
    for j in range(0, len(data), 16):
        pad = encrypt(((counter0 + j // 16) % 2**128).to_bytes(16, "big"), key)
        out += xor(data[j:j + 16], pad)
    return out


# ------------------------------------------------------------------ XTS (IEEE 1619), with ciphertext stealing
def times_alpha(t):                          # multiply by x in GF(2^128) mod x^128 + x^7 + x^2 + x + 1
    n = int.from_bytes(t, "little") << 1
    if n >> 128:
        n ^= (1 << 128) | 0x87
    return n.to_bytes(16, "little")


def _xex(k1, t, block, enc=True):
    f = encrypt if enc else decrypt
    return xor(f(xor(block, t), k1), t)


def xts_encrypt(k1, k2, unit, data):
    assert len(data) >= 16
    t = encrypt(unit.to_bytes(16, "little"), k2)
    m, b = divmod(len(data), 16)
    tweaks = []
    for _ in range(m + 1):
        tweaks.append(t)
        t = times_alpha(t)
    out = [_xex(k1, tweaks[j], data[16 * j:16 * j + 16]) for j in range(m)]
    if b:                                    # steal: the last full block lends its tail to the partial block
        cc = out[m - 1]
        pp = data[16 * m:] + cc[b:]
        out[m - 1] = _xex(k1, tweaks[m], pp)
        out.append(cc[:b])
    return b"".join(out)


def xts_decrypt(k1, k2, unit, data):
    t = encrypt(unit.to_bytes(16, "little"), k2)
    m, b = divmod(len(data), 16)
    tweaks = []
    for _ in range(m + 1):
        tweaks.append(t)
        t = times_alpha(t)
    if not b:
        return b"".join(_xex(k1, tweaks[j], data[16 * j:16 * j + 16], False) for j in range(m))
    out = [_xex(k1, tweaks[j], data[16 * j:16 * j + 16], False) for j in range(m - 1)]
    pp = _xex(k1, tweaks[m], data[16 * (m - 1):16 * m], False)
    cc = data[16 * m:] + pp[b:]
    out.append(_xex(k1, tweaks[m - 1], cc, False))
    out.append(pp[:b])
    return b"".join(out)


# ------------------------------------------------------------------ GF(2^128) as GCM defines it
R = 0xE1 << 120                              # the bit string 11100001 || 0^120


def num(b):
    return int.from_bytes(b, "big")


def blk(n):
    return n.to_bytes(16, "big")


def gmul(x, y):                              # SP 800-38D Algorithm 1, bit by bit
    z, v = 0, y
    for i in range(127, -1, -1):
        if (x >> i) & 1:
            z ^= v
        v = (v >> 1) ^ R if v & 1 else v >> 1
    return z


def gpow(x, e):
    r = 1 << 127                             # the element 1 (the first bit of the block)
    while e:
        if e & 1:
            r = gmul(r, x)
        x, e = gmul(x, x), e >> 1
    return r


def gf_inv(x):                               # x^(2^128 - 2)
    return gpow(x, 2**128 - 2)


def gf_sqrt(x):                              # squaring is a bijection; its inverse is x^(2^127)
    for _ in range(127):
        x = gmul(x, x)
    return x


def _pad(b):
    return b + bytes(-len(b) % 16)


def ghash(h, aad, c):                        # S = GHASH_H(A || pad || C || pad || len(A) || len(C))
    x = _pad(aad) + _pad(c) + (8 * len(aad)).to_bytes(8, "big") + (8 * len(c)).to_bytes(8, "big")
    y = 0
    for j in range(0, len(x), 16):
        y = gmul(y ^ num(x[j:j + 16]), h)
    return y


def gcm_encrypt(key, iv, p, aad=b""):        # 96-bit IV, 128-bit tag
    h = num(encrypt(bytes(16), key))
    j0 = num(iv + b"\x00\x00\x00\x01")
    c = ctr(key, j0 + 1, p)                  # inc32 equals +1 here: the low word never wraps in these examples
    s = ghash(h, aad, c)
    return c, blk(num(encrypt(blk(j0), key)) ^ s)
```

</details>

### How long the tag must be {#tag-length}

SP 800-38D allows tags of 128, 120, 112, 104 or 96 bits, and 64 or 32 bits only for special applications under extra limits. A random guess at a $t$-bit tag is right with probability $2^{-t}$, but GHASH lets an attacker do better. Ferguson showed in 2005 that the polynomial structure allows a targeted forgery that succeeds with probability about $n/2^t$, where $n$ is the number of blocks in the GHASH input (the padded associated data, the padded ciphertext and the length block). Each success also leaks information about $H$, and once $H$ is known every forgery succeeds. For 32-bit and 64-bit tags the standard therefore limits both the length of each message and the number of decryption attempts under one key; with 32-bit tags and messages of at most 64 bytes, for example, the key must change after $2^{20}$ attempts.

The rule matters for memory, where every byte of tag costs DRAM. A 64-byte line with a full 128-bit tag spends 16 bytes, a quarter of the line, on the tag, so memory engines use truncated MACs, 56 bits per line in the engine of Intel SGX, and accept the higher forgery rate, a trade-off that [hashes, MACs and lightweight AEAD](/hashes-macs-and-lightweight-aead#tag-truncation) quantifies.

**Problem.** An engine protects 64-byte lines with GCM and a 32-bit tag, using the line's 8-byte address as associated data. Estimate the probability that one targeted forgery attempt succeeds, and the expected number of successes if the attacker gets the $2^{18}$ attempts that the standard's table allows for messages of up to 128 bytes. How does a 64-bit tag change the first number?

> [!SOLUTION] Show solution
>
> 1. Count the GHASH input: the 8-byte address pads to 1 block, the 64-byte ciphertext is 4 blocks, and the length block is 1 more, so
>
>    $$n = 1 + 4 + 1 = 6 .$$
>
> 2. One targeted attempt succeeds with probability about
>
>    $$\frac{n}{2^{t}} = \frac{6}{2^{32}} \approx 1.40 \times 10^{-9},$$
>
>    six times the chance of a blind guess, $2^{-32} \approx 2.33 \times 10^{-10}$.
>
> 3. The combined length of ciphertext and associated data is $64 + 8 = 72$ bytes, which falls in the table's row for at most 128 bytes. Over its $2^{18}$ attempts the expected number of successes is
>
>    $$2^{18} \cdot \frac{6}{2^{32}} = \frac{6}{2^{14}} \approx 3.66 \times 10^{-4} .$$
>
> 4. With a 64-bit tag one attempt succeeds with probability $6/2^{64} \approx 3.25 \times 10^{-19}$, so the limits on attempts become far looser.

<Quiz id="q6" />

## A repeated GCM IV gives away the hash key {#gcm-reuse}

SP 800-38D treats the uniqueness of IVs as "almost as important as the secrecy of the key": the probability that one key is ever used with the same IV on two different inputs must be at most $2^{-32}$. A repeat loses more than confidentiality. In 2006 Joux pointed out, in comments to NIST on the draft standard, that two messages under one IV reveal the hash subkey $H$, and with it the ability to forge tags for any message.

**The algebra for one-block messages.** Take two messages of one block each, encrypted with the same key and IV and without associated data. Both tags have the form $T = C \, H^2 \oplus L \, H \oplus E_K(J_0)$. The two length blocks are equal, and $E_K(J_0)$ is the same because the IV is the same, so both terms cancel in the XOR of the tags:

$$
T_1 \oplus T_2 = (C_1 \oplus C_2) \, H^2 .
$$

The attacker knows both ciphertexts and both tags, so it can divide:

$$
H^2 = (T_1 \oplus T_2) \cdot (C_1 \oplus C_2)^{-1} .
$$

Squaring is a bijection in a field of characteristic 2, so $H^2$ has exactly one square root, $H = (H^2)^{2^{127}}$. With $H$ known, the mask follows from either tag, $E_K(J_0) = T_1 \oplus \mathrm{GHASH}_H(C_1)$, and the attacker can compute a valid tag for any ciphertext under that IV.

The program does this to the chapter's own GCM. It first checks the model against test case 2, then encrypts two payment orders under one key and one IV, recovers $H$, flips bits of the first ciphertext to change its plaintext, exactly as in plain counter mode, and computes a tag for the result.

```python title="gcm_reuse.py"
# GCM with a repeated IV: recover the hash key H from two tags, then forge a third message.
from aes_ref import encrypt
from modes import blk, gcm_encrypt, gf_inv, gf_sqrt, ghash, gmul, num, xor

c, t = gcm_encrypt(bytes(16), bytes(12), bytes(16))        # McGrew-Viega test case 2
print("test case 2:", c.hex(), t.hex())

key, iv = bytes(range(16)), bytes(range(12))               # one IV, used twice
p1, p2 = b"pay alice   $100", b"pay bob     $250"
c1, t1 = gcm_encrypt(key, iv, p1)
c2, t2 = gcm_encrypt(key, iv, p2)
# T = C*H^2 + L*H + E_K(J0); with equal lengths the last two terms cancel in T1 + T2
h = gf_sqrt(gmul(num(t1) ^ num(t2), gf_inv(num(c1) ^ num(c2))))
print("recovered H:", blk(h).hex())
print("true H     :", encrypt(bytes(16), key).hex())

mask = num(t1) ^ ghash(h, b"", c1)                         # E_K(J0), the tag mask
p3 = b"pay mallory $999"
c3 = xor(c1, xor(p1, p3))                                  # bit flips, as in plain CTR
print("forged tag :", blk(mask ^ ghash(h, b"", c3)).hex())
print("real tag   :", gcm_encrypt(key, iv, p3)[1].hex())
```

```text id="gcm-reuse-out"
test case 2: 0388dace60b6a392f328c2b971b2fe78 ab6e47d42cec13bdf53a67b21257bddf
recovered H: c6a13b37878f5b826f4f8162a1c8d879
true H     : c6a13b37878f5b826f4f8162a1c8d879
forged tag : 7e46390c8760e383cdb20ce451e68f29
real tag   : 7e46390c8760e383cdb20ce451e68f29
```

The recovered $H$ equals AES of the zero block under the key, which the attacker never saw, and the forged tag for `pay mallory $999` is exactly the tag the key holder would compute. A receiver checking that tag accepts the forgery. The AES key itself stays secret; the attacker needs only $H$ and the mask.

**Longer messages.** With messages of $\ell$ ciphertext blocks and no associated data, the XOR of the tags gives a polynomial equation in $H$ of degree $\ell + 1$, and $H$ is one of its roots. Polynomials over a finite field can be factored efficiently, so the attacker gets a short list of candidates for $H$ and tries each one in a forged message sent to the receiver. Two messages under one IV are enough.

**It happens in practice.** In 2016 Böck, Zauner, Devlin, Somorovsky and Jovanovic scanned the Internet for TLS servers using AES-GCM (USENIX WOOT). They found 184 HTTPS servers that repeated nonces, which fully breaks the authenticity of their connections, and over 70,000 that chose nonces at random, which is safe only while the number of messages per key stays far below the birthday bound.

**Defences.** SP 800-38D gives two ways to build IVs. The deterministic construction concatenates a fixed field naming the device or context with an invocation counter, so IVs are unique by construction as long as the counter never repeats. The random construction draws at least 96 random bits per IV, and then the key may be used for at most $2^{32}$ encryptions, which keeps the chance of any repeat within the $2^{-32}$ requirement. In a memory engine, the IV comes from the address and a per-line version, as in counter mode, and the hardware must make sure versions never go back.

> [!DEEPER] Going deeper
> Nonce-misuse-resistant modes limit the damage instead of forbidding the mistake. AES-GCM-SIV (Gueron, Langley and Lindell, RFC 8452, 2019) first computes a polynomial hash of the whole message and derives the counter-mode IV from it and the nonce, a synthetic IV. A repeated nonce then reveals only whether the same message was encrypted twice. The price is two passes over the data, which rules it out for an engine that must encrypt a line as it streams past.

<Quiz id="q7" />

## Choosing a mode for memory {#mode-choice}

A memory engine sits between the last-level cache and DRAM and encrypts whole lines. Its requirements differ from those of a network link or a disk:

- **Random access at line granularity.** Any line may be read or written at any time, independently of its neighbours.
- **Latency on the read path.** Every cache miss waits for the engine, so cycles added after the data arrives slow the processor directly.
- **Metadata.** Anything stored per line (a version, a tag) costs DRAM capacity and bandwidth, and must itself be protected.
- **Freshness.** An attacker with physical access can replay old lines unless versions are kept where it cannot roll them back.

The modes in this chapter meet these requirements differently:

| Mode | Random access | Extra per line | Read latency after data arrives | Integrity | Equal writes at one address |
|---|---|---|---|---|---|
| ECB | yes | none | full AES | no | equal ciphertext, also across addresses |
| CBC | decryption only | IV | full AES | no | equal if the IV is reused |
| CTR | yes | version | one XOR (pad precomputed) | no, bit-precise flips | differ (version changes) |
| XTS | yes | none | full AES (tweak precomputed) | no, flips scramble a block | equal ciphertext |
| GCM | yes | version and tag | XOR, then tag check | yes, with a trusted version | differ |

CBC appears in the table because the classic interview question asks why memory engines avoid it. CBC chains each block into the next, so encryption of a line is serial; a per-line IV must be stored and must be unpredictable; changing one block of a line changes every later ciphertext block; and it has neither integrity nor any speed advantage over CTR, while its decryption needs the inverse cipher on the critical path.

Deployed designs fall into two families. Engines that only need confidentiality against physical attackers, such as Intel's TME and AMD's memory encryption, use XTS or, in AMD's first generation, an XTS-style mode: no metadata and no capacity loss, at the price of a full AES latency on each read. Engines that must also detect tampering and replay, such as the engine Gueron described for Intel SGX in 2016, use counter mode with per-line versions, a MAC per line and a tree over the versions. They hide the AES latency by precomputing pads, and pay instead with metadata traffic. GCM is the textbook version of that second family. Its polynomial tag is cheap in hardware, but its IV rule becomes the version-counter rule, and its tag length becomes a DRAM budget. [Memory integrity and replay protection](/memory-integrity-and-replay-protection) builds the version tree.

<Quiz id="q8" />

## A last exercise: review an engine design {#last-exercise}

A design team proposes an engine for a microcontroller's external RAM. Each 32-byte line is encrypted with AES-CTR. The counter block is the line address followed by a 32-bit per-line write counter, and the write counters live in a small on-chip SRAM that is cleared at reset. The AES key is fixed in fuses at manufacture. The team says that a GCM-style tag "can be added later". Find the weaknesses and propose fixes.

> [!SOLUTION] Show solution
>
> 1. **The counters restart at reset while the key stays.** After every reset, the first write to a line reuses the counter block of the first write after the previous reset, so the pad repeats and an attacker with two RAM snapshots, one from each boot, gets $P_1 \oplus P_2$ for every line rewritten. Fix: derive a fresh key at every boot from the fused key and a boot counter kept in monotonic non-volatile storage, or store the counters in non-volatile memory.
> 2. **The two blocks of a line collide with the next write.** A 32-byte line is two AES blocks and needs two counter blocks. If the engine makes the second one by adding 1 to the low bits, as the standard incrementing function does, the second block of write $v$ uses the same counter block as the first block of write $v + 1$, and the pad repeats on every rewrite of the line. Fix: give the counter block a separate block-index field (line address, write counter, index of the 16-byte block in the line), so that blocks and writes can never share a counter block.
> 3. **The counters wrap.** A 32-bit counter allows $2^{32}$ writes per line before the pad repeats. That is far beyond the life of most lines, but a hot line written once per microsecond wraps in about 72 minutes. Fix: re-key before any counter can wrap, or widen the counter.
> 4. **No integrity.** Counter mode lets an attacker flip chosen bits in any line. Fix: add a MAC per line over the address, the counter and the ciphertext, which stops spoofing and splicing.
> 5. **Adding GCM later will not stop replay by itself.** A tag bound to a counter stored in external RAM can be replayed together with its counter. The counters must stay on chip, as here, or under a tree whose root is on chip.
> 6. **What the design gets right.** Counter mode allows the pad to be computed while the external RAM is read, which suits a slow memory bus, and the address in the counter block separates lines once each block of a line has its own index field.

The per-line MAC is the missing piece of that design, and the next chapter, [hashes, MACs and lightweight AEAD](/hashes-macs-and-lightweight-aead), supplies the choices: HMAC, the Carter-Wegman family that GHASH belongs to, the tag lengths a memory engine can afford, and Ascon, the lightweight AEAD that NIST standardised for small devices.
