---
title: "Nonce-Misuse Resistance: SIV, AES-SIV, AES-GCM-SIV and Key Commitment"
slug: "nonce-misuse-resistance"
date: "2026-12-24"
updated: "2026-12-24"
description: "What an AEAD can still promise when a nonce repeats: the synthetic-IV construction and its bound, AES-SIV with S2V, AES-GCM-SIV with POLYVAL, the price of a second pass, and why most AEADs do not commit to their key."
tags: [cryptography, aead, nonce-reuse, siv, aes-siv, aes-gcm-siv, polyval, key-commitment]
series: "cryptography"
series_order: 24
teaches: [nonce-misuse-resistance, siv-construction, aes-siv-s2v, aes-gcm-siv, polyval, online-vs-offline-aead, key-commitment, nonce-defence-in-depth]
mentions: [aes-gcm, chacha20-poly1305, ctr-mode, cmac, ghash, birthday-bound]
prerequisites: [counter-mode-and-malleability, aes-gcm-and-chacha20-poly1305]
merged_from: []
---

AES-GCM and ChaCha20-Poly1305 ask one thing of the programmer: a key must never encrypt two messages with the same nonce. The chapter on [AES-GCM and ChaCha20-Poly1305](/aes-gcm-and-chacha20-poly1305) showed what happens when that rule breaks. The keystream repeats, so the XOR of two ciphertexts equals the XOR of the two plaintexts, and the two tags give an attacker equations whose solution is the hash key, after which forgeries are easy. This chapter is about schemes designed for the day the rule breaks anyway. They are called nonce-misuse-resistant, and the two standard ones are AES-SIV and AES-GCM-SIV.

We start with how nonces come to repeat in real systems and what a scheme can promise when they do. Then we build the synthetic-IV (SIV) construction, its two standard instances and their costs. The last sections turn to a separate gap in standard AEADs, key commitment, and to the layered nonce discipline that real systems use. The programs are small from-scratch models written for learning and checked against the published test vectors; real systems should use a vetted cryptographic library.

## How nonces repeat in practice {#field-failures}

Nonce reuse is among the most common ways authenticated encryption fails in deployed systems. The cause is nearly always operational: the mathematics of GCM is sound, but the code or the machine around it hands out the same nonce twice. The failures fall into a few families.

- **Servers that repeat nonces.** In 2016 Böck, Zauner, Devlin, Somorovsky and Jovanovic scanned the Internet for TLS servers using AES-GCM. They found 184 HTTPS servers that repeated nonces, which let them inject forged content into encrypted connections, and over 70,000 servers that chose nonces at random, which is safe only while the amount of data under one key stays small.
- **Library bugs around session state.** TLS libraries have had bugs in session resumption and renegotiation, where connection state is copied or rebuilt and a nonce counter starts again from a value it has already used.
- **Virtual machine snapshots.** Restoring a snapshot also restores the state of the random number generator, so two clones of one snapshot can draw the same "random" nonces. Systems mitigate this with fork and VM-generation detection, which reseeds the generator when the machine notices that it has been duplicated.
- **Small embedded devices.** A sensor with a weak entropy source draws poor random nonces, and a device without persistent storage keeps its message counter in RAM, so every power cycle restarts the counter from zero.

None of these is a flaw in the cipher, and each is hard to rule out by reading code. Misuse resistance asks what a scheme can still guarantee once a nonce does repeat.

> [!DEFINITION] Nonce-misuse-resistant AEAD
> We call an AEAD scheme **nonce-misuse-resistant** (NMR) when confidentiality (IND-CPA) and ciphertext integrity (INT-CTXT) still hold when the adversary may repeat nonces. The only information allowed to leak is whether the same triple of nonce $N$, associated data $A$ and message $m$ was encrypted twice.

The exception in the last sentence cannot be removed. An encryption algorithm that receives the same key, nonce, associated data and message twice has nothing that could make its two outputs differ, except fresh randomness, and reliable randomness is exactly what the failing systems lacked. An NMR scheme is therefore deterministic for a fixed $(N, A, m)$: the same triple always produces the same ciphertext, and anyone who sees both learns that the two messages were equal. In the strongest form of IND-CPA, even two encryptions of one message must look unrelated, so no NMR scheme meets that form when nonces repeat. The definition asks for the best that remains possible, which is that equality of whole triples is the only leak.

![Two columns under the heading one key, one nonce, used twice. Left, standard AEAD (GCM, ChaCha20-Poly1305): the keystream repeats so c1 xor c2 equals m1 xor m2, and the tags expose the hash key, allowing forgeries; confidentiality and integrity both fail. Right, misuse-resistant AEAD (AES-SIV, AES-GCM-SIV): different messages give unrelated ciphertexts, and the same N, A and m give an identical output, so only equality leaks; the damage is contained.](figures/reuse-outcomes.svg)

*Figure 1. A repeated nonce breaks a standard AEAD completely; a misuse-resistant one leaks only whether a whole input repeated.*

<Quiz id="q1" />

## The synthetic IV construction {#siv}

Rogaway and Shrimpton proposed the SIV construction at EUROCRYPT 2006, in a paper on the key-wrap problem. In a CTR-based AEAD the nonce supplies the starting counter, and reuse hurts because two messages then share a keystream. SIV computes the starting point from the message itself, with a pseudorandom function (PRF). The IV is deterministic, since the same inputs always give the same IV, and yet unpredictable to anyone without the key.

SIV uses two independent keys $k_1$ and $k_2$:

$$
\begin{aligned}
\mathrm{SIV} &= \mathrm{PRF}_{k_1}(A, N, m),\\
c &= \mathrm{CTR}_{k_2}(\mathrm{SIV}, m),
\end{aligned}
$$

and the output is the pair $(\mathrm{SIV}, c)$. The synthetic IV has two jobs: it is the starting counter block for CTR, and it is the authentication tag. The PRF is usually a block-cipher MAC such as CMAC or PMAC, which accepts inputs of any length and returns one block.

Decryption runs the steps in the other order. The receiver uses the received SIV as the counter start, recovers a candidate $m$ from $c$, recomputes $\mathrm{PRF}_{k_1}(A, N, m)$ and accepts only if the result equals the received SIV. A forger who changes any bit of $c$, $A$, $N$ or the SIV has to make a pseudorandom 128-bit value come out right.

![Pass 1: A, N and m enter a box PRF with key k1, which outputs the SIV. Pass 2: the SIV goes right into a box CTR with key k2 as the starting counter, and m enters that box from above; it outputs c. The output is SIV followed by c, and a note says that the SIV is both the tag and the starting counter.](figures/siv.svg)

*Figure 2. SIV in two passes: the PRF reads the whole message to make the SIV, then CTR reads the message again to encrypt it.*

**Why a repeated nonce does little harm.** Suppose the same $N$ and $A$ are used with two different messages $m \ne m'$. The PRF sees two different inputs, so the two SIVs are unrelated 128-bit values, and CTR starts from two unrelated points. The keystreams have nothing in common, and $c \oplus c'$ tells the attacker nothing about $m \oplus m'$. Only when the whole triple repeats does the output repeat, and then the attacker learns one bit of information: the two messages were the same.

**What it costs.** The PRF needs the entire message before CTR can produce the first ciphertext byte, because the SIV depends on every bit of $m$. Encryption therefore reads the message twice, once to compute the SIV and once to encrypt it. That suits short messages such as wrapped keys, tokens and database fields, and suits long streams badly, a point the section on [online and offline AEAD](#online-offline) takes up.

> [!THEOREM] Security of SIV
> Let $F$ be a PRF with $n$-bit outputs and let $E$ be an $n$-bit block cipher used in CTR mode, modelled as a random permutation. Then SIV built from $F$ and $E$ is a nonce-misuse-resistant AEAD: for every adversary $\mathcal{A}$ whose queries cover $\sigma$ blocks in total there is an adversary $\mathcal{B}$ against $F$ with
>
> $$
> \mathrm{Adv}^{\mathrm{NMR}}(\mathcal{A}) \le \mathrm{Adv}^{\mathrm{PRF}}_F(\mathcal{B}) + \frac{\sigma^2}{2^{n+1}}.
> $$

> [!PROOF]
> Replace $F$ by a truly random function. The adversary's success changes by at most the advantage of an adversary $\mathcal{B}$ that runs $\mathcal{A}$ and answers its queries with whichever function it was given, which is the first term. After the swap, each query with a new triple $(A, N, m)$ gets an SIV that is uniform and independent of everything before it. Repeated triples are left out, because their outputs are allowed to repeat. CTR mode started at independent uniform points produces uniform keystream unless the counter ranges of two queries overlap, and with $\sigma$ blocks in all the chance of any overlap is at most about $\sigma^2/2^{n+1}$. Without an overlap, every ciphertext is independent of its message. For integrity, a forgery needs a fresh triple whose random-function value equals the SIV it carries, which happens with probability $2^{-n}$ per attempt.

To see the size of the second term, take AES, so $n = 128$, and let one key encrypt $\sigma = 2^{48}$ blocks, which is 4 PiB. Then

$$
\frac{\sigma^2}{2^{n+1}} = \frac{2^{96}}{2^{129}} = 2^{-33}.
$$

This is the birthday bound that AES-SIV shares with AES-GCM. The term only approaches 1 near $2^{64}$ blocks, and designers keep each key far below that.

<Quiz id="q2" />

## AES-SIV and the S2V function {#aes-siv}

RFC 5297 (2008) standardises SIV with AES-CMAC as the PRF and AES in CTR mode as the cipher. An AES-SIV key is two AES keys side by side, so it is 256, 384 or 512 bits long; the first half is $k_1$ for CMAC and the second half is $k_2$ for CTR.

CMAC, from NIST SP 800-38B, is CBC-MAC over the blocks of the message, with the last block first XORed with one of two subkeys derived from $E_k(0^{128})$. A later chapter studies it in depth. Here it is simply a PRF that maps any byte string to 128 bits.

CMAC takes a single string, while SIV must authenticate a vector of them: any number of associated-data fields, the nonce and the plaintext, with no ambiguity about where one ends and the next begins. The function S2V ("string to vector") turns a vector $S_1, \dots, S_n$ into one 128-bit value, with the header fields and nonce first and the plaintext always last. It uses doubling, $\mathrm{dbl}$, which is multiplication by $x$ in $GF(2^{128})$ modulo $x^{128} + x^7 + x^2 + x + 1$: shift the 128-bit string left by one bit, and if a 1 fell off the top, XOR the constant 0x87 into the last byte.

$$
\begin{aligned}
D_0 &= \mathrm{CMAC}_{k_1}(0^{128}),\\
D_i &= \mathrm{dbl}(D_{i-1}) \oplus \mathrm{CMAC}_{k_1}(S_i),
\end{aligned}
$$

for $i = 1, \dots, n-1$. The last string is folded in differently. If $S_n$ is at least 16 bytes long, $D_{n-1}$ is XORed into its last 16 bytes, an operation written $S_n \oplus_{\mathrm{end}} D_{n-1}$ ("xorend"). If it is shorter, it is padded with a 1 bit and zeros to 16 bytes and XORed with $\mathrm{dbl}(D_{n-1})$. One last CMAC of the result gives the SIV.

The doubling is what keeps the fields apart. Each string's CMAC is multiplied by a different power of $x$ before the values are combined, so swapping two header fields, or moving bytes from one field into the next, changes the result. A plain XOR of the CMACs would not notice a swap.

```python id="s2v-core"
def s2v(k1, strings):               # strings: header parts and nonce first, plaintext last
    d = cmac(k1, bytes(16))
    for s in strings[:-1]:
        d = xor(dbl(d), cmac(k1, s))
    last = strings[-1]
    if len(last) >= 16:             # xorend: fold d into the last 16 bytes
        t = last[:-16] + xor(last[-16:], d)
    else:                           # short: double once more and pad 10...0
        t = xor(dbl(d), last + b"\x80" + bytes(15 - len(last)))
    return cmac(k1, t)
```

Before CTR starts, AES-SIV clears two bits of the SIV, bit 63 and bit 31 counting from the right, and uses the result as the first counter block. An implementation can then increment the counter with ordinary 32-bit or 64-bit additions without a carry ever crossing into the next word. The full program builds AES-SIV on top of a toy AES and a toy CMAC (both in the boxes below), and reproduces both examples of RFC 5297: one deterministic, with a single header string and no nonce, and one nonce-based, with two header strings and a nonce.

<details><summary>Full program: AES with 128- and 256-bit keys</summary>

```python title="aes.py"
# AES encryption (128- and 256-bit keys) from FIPS 197, for learning only.
# Real systems use a vetted library. SIV, GCM-SIV and GCM only ever call
# the forward cipher, so decryption is left out.

def xtime(a):                       # multiply by x in GF(2^8)
    a <<= 1
    return a ^ 0x11B if a & 0x100 else a


def gmul(a, b):
    r = 0
    while b:
        if b & 1:
            r ^= a
        a, b = xtime(a), b >> 1
    return r


def _sbox():                        # inverse in GF(2^8), then the affine map
    box = []
    for x in range(256):
        inv = next((y for y in range(1, 256) if gmul(x, y) == 1), 0)
        s = inv
        for i in range(1, 5):
            s ^= ((inv << i) | (inv >> (8 - i))) & 0xFF
        box.append(s ^ 0x63)
    return box


SBOX = _sbox()


def expand(key):                    # the key schedule, as a list of 4-byte words
    nk = len(key) // 4
    nr = nk + 6
    w = [list(key[4 * i:4 * i + 4]) for i in range(nk)]
    rc = 1
    for i in range(nk, 4 * (nr + 1)):
        t = list(w[i - 1])
        if i % nk == 0:
            t = [SBOX[b] for b in t[1:] + t[:1]]
            t[0] ^= rc
            rc = xtime(rc)
        elif nk == 8 and i % nk == 4:
            t = [SBOX[b] for b in t]
        w.append([a ^ b for a, b in zip(w[i - nk], t)])
    return w, nr


def encrypt(key, block):            # one 16-byte block; the state is in column order
    w, nr = expand(key)
    s = [b ^ k for b, k in zip(block, sum(w[0:4], []))]
    for r in range(1, nr + 1):
        s = [SBOX[b] for b in s]
        s = [s[(i + 4 * (i % 4)) % 16] for i in range(16)]         # ShiftRows
        if r < nr:                                                 # MixColumns
            t = []
            for c in range(4):
                a = s[4 * c:4 * c + 4]
                for i in range(4):
                    t.append(gmul(a[i], 2) ^ gmul(a[(i + 1) % 4], 3) ^ a[(i + 2) % 4] ^ a[(i + 3) % 4])
            s = t
        s = [b ^ k for b, k in zip(s, sum(w[4 * r:4 * r + 4], []))]
    return bytes(s)


if __name__ == "__main__":
    pt = bytes.fromhex("00112233445566778899aabbccddeeff")
    for key, want in [("000102030405060708090a0b0c0d0e0f", "69c4e0d86a7b0430d8cdb78070b4c55a"),
                      ("000102030405060708090a0b0c0d0e0f101112131415161718191a1b1c1d1e1f",
                       "8ea2b7ca516745bfeafc49904b496089")]:
        ct = encrypt(bytes.fromhex(key), pt).hex()
        print(f"AES-{4 * len(key)}: {ct}", "matches FIPS 197" if ct == want else "MISMATCH")
```

```text id="aes-out"
AES-128: 69c4e0d86a7b0430d8cdb78070b4c55a matches FIPS 197
AES-256: 8ea2b7ca516745bfeafc49904b496089 matches FIPS 197
```

</details>

<details><summary>Full program: AES-CMAC</summary>

```python title="cmac.py"
# AES-CMAC (NIST SP 800-38B, RFC 4493), for learning only.
from aes import encrypt


def dbl(x):                         # multiply a 16-byte string by x in GF(2^128)
    n = int.from_bytes(x, "big") << 1
    if n >> 128:
        n ^= (1 << 128) | 0x87
    return n.to_bytes(16, "big")


def xor(a, b):
    return bytes(p ^ q for p, q in zip(a, b))


def cmac(key, msg):
    k1 = dbl(encrypt(key, bytes(16)))
    k2 = dbl(k1)
    blocks = [msg[i:i + 16] for i in range(0, len(msg), 16)] or [b""]
    last = blocks.pop()
    if len(last) == 16:                       # a full last block takes K1
        last = xor(last, k1)
    else:                                     # a short one is padded 10...0 and takes K2
        last = xor(last + b"\x80" + bytes(15 - len(last)), k2)
    state = bytes(16)
    for b in blocks + [last]:                 # CBC-MAC over the blocks
        state = encrypt(key, xor(state, b))
    return state


if __name__ == "__main__":
    key = bytes.fromhex("2b7e151628aed2a6abf7158809cf4f3c")
    m = bytes.fromhex("6bc1bee22e409f96e93d7e117393172aae2d8a571e03ac9c9eb76fac45af8e51"
                      "30c81c46a35ce411e5fbc1191a0a52eff69f2445df4f9b17ad2b417be66c3710")
    want = {0: "bb1d6929e95937287fa37d129b756746", 16: "070a16b46b4d4144f79bdd9dd04a287c",
            40: "dfa66747de9ae63030ca32611497c827", 64: "51f0bebf7e3b9d92fc49741779363cfe"}
    for n, t in want.items():
        got = cmac(key, m[:n]).hex()
        print(f"CMAC of {n:2d} bytes: {got}", "matches RFC 4493" if got == t else "MISMATCH")
```

```text id="cmac-out"
CMAC of  0 bytes: bb1d6929e95937287fa37d129b756746 matches RFC 4493
CMAC of 16 bytes: 070a16b46b4d4144f79bdd9dd04a287c matches RFC 4493
CMAC of 40 bytes: dfa66747de9ae63030ca32611497c827 matches RFC 4493
CMAC of 64 bytes: 51f0bebf7e3b9d92fc49741779363cfe matches RFC 4493
```

</details>

<details><summary>Full program: AES-SIV with the two RFC 5297 examples</summary>

```python title="siv.py"
# AES-SIV (RFC 5297) built from AES-CMAC, for learning only.
from aes import encrypt
from cmac import cmac, dbl, xor


def s2v(k1, strings):               # strings: header parts and nonce first, plaintext last
    d = cmac(k1, bytes(16))
    for s in strings[:-1]:
        d = xor(dbl(d), cmac(k1, s))
    last = strings[-1]
    if len(last) >= 16:             # xorend: fold d into the last 16 bytes
        t = last[:-16] + xor(last[-16:], d)
    else:                           # short: double once more and pad 10...0
        t = xor(dbl(d), last + b"\x80" + bytes(15 - len(last)))
    return cmac(k1, t)


def ctr(k2, siv, data):             # CTR mode started at the SIV, two bits cleared
    q = int.from_bytes(siv, "big") & ~((1 << 63) | (1 << 31))
    out = b""
    for i in range(0, len(data), 16):
        pad = encrypt(k2, ((q + i // 16) % (1 << 128)).to_bytes(16, "big"))
        out += xor(data[i:i + 16], pad)
    return out


def siv_encrypt(key, headers, plaintext):
    k1, k2 = key[:len(key) // 2], key[len(key) // 2:]
    v = s2v(k1, headers + [plaintext])
    return v + ctr(k2, v, plaintext)


def siv_decrypt(key, headers, output):
    k1, k2 = key[:len(key) // 2], key[len(key) // 2:]
    v, c = output[:16], output[16:]
    p = ctr(k2, v, c)
    return p if s2v(k1, headers + [p]) == v else None     # reject: return nothing


if __name__ == "__main__":
    h = bytes.fromhex
    key1 = h("fffefdfcfbfaf9f8f7f6f5f4f3f2f1f0f0f1f2f3f4f5f6f7f8f9fafbfcfdfeff")
    ad1 = [h("101112131415161718191a1b1c1d1e1f2021222324252627")]
    out1 = siv_encrypt(key1, ad1, h("112233445566778899aabbccddee"))
    key2 = h("7f7e7d7c7b7a79787776757473727170404142434445464748494a4b4c4d4e4f")
    ad2 = [h("00112233445566778899aabbccddeeffdeaddadadeaddadaffeeddccbbaa99887766554433221100"),
           h("102030405060708090a0"), h("09f911029d74e35bd84156c5635688c0")]   # AD1, AD2, nonce
    out2 = siv_encrypt(key2, ad2, b"this is some plaintext to encrypt using SIV-AES")
    want1 = "85632d07c6e8f37f950acd320a2ecc9340c02b9690c4dc04daef7f6afe5c"
    want2 = ("7bdb6e3b432667eb06f4d14bff2fbd0fcb900f2fddbe404326601965c889bf17"
             "dba77ceb094fa663b7a3f748ba8af829ea64ad544a272e9c485b62a3fd5c0d")
    for name, out, want, key, ad in [("A.1", out1, want1, key1, ad1), ("A.2", out2, want2, key2, ad2)]:
        print(f"{name}: SIV {out[:16].hex()}", "matches RFC 5297" if out.hex() == want else "MISMATCH")
        bad = out[:-1] + bytes([out[-1] ^ 1])               # flip one ciphertext bit
        print(f"     decrypts: {siv_decrypt(key, ad, out) is not None},"
              f" with one bit flipped: {siv_decrypt(key, ad, bad) is not None}")
```

```text id="siv-out"
A.1: SIV 85632d07c6e8f37f950acd320a2ecc93 matches RFC 5297
     decrypts: True, with one bit flipped: False
A.2: SIV 7bdb6e3b432667eb06f4d14bff2fbd0f matches RFC 5297
     decrypts: True, with one bit flipped: False
```

</details>

When the program runs, both synthetic IVs and both ciphertexts match the RFC, each output decrypts, and flipping the last bit of a ciphertext makes the recomputed SIV disagree, so the receiver rejects it. In the second example the plaintext is 47 bytes, long enough for xorend; in the first it is 14 bytes, so S2V takes the padding branch.

> [!DEEPER] Going deeper: deterministic AEAD and key wrapping
> RFC 5297 allows AES-SIV with no nonce at all, as in its first example. The result is a deterministic AEAD: equal plaintexts under equal headers give equal ciphertexts, and nothing else leaks. For wrapping a key that is itself random, equality never happens in practice, so no nonce is needed, which is the key-wrap problem that SIV was invented to solve. The RFC allows up to 126 associated-data strings and a plaintext of up to $2^{132}$ bytes, and it notes that an implementation using 32-bit counter additions can protect at most $2^{39} - 128$ bits per message.

<Quiz id="q3" />

## Repeating a nonce with AES-SIV {#siv-reuse}

The next program encrypts two messages of 17 bytes that differ in a few places, first with plain CTR mode and then with AES-SIV, using the same key and the same nonce both times. It then encrypts the first message a second time.

```python title="siv_reuse.py"
# One key, one nonce used three times: plain CTR mode against AES-SIV.
from aes import encrypt
from siv import siv_encrypt, xor

key = bytes(range(32))                     # demo key; SIV splits it into k1 and k2
nonce = bytes.fromhex("0102030405060708090a0b0c")
m1, m2 = b"PAY 0100 TO ALICE", b"PAY 9100 TO MALLO"

def ctr(k, n, m):                          # counter blocks: nonce, then a 32-bit count
    pads = b"".join(encrypt(k, n + i.to_bytes(4, "big")) for i in range(1, 3))
    return xor(m, pads)

x = xor(ctr(key[:16], nonce, m1), ctr(key[:16], nonce, m2))
print("CTR: c1 xor c2 == m1 xor m2:", x == xor(m1, m2))
print("CTR: positions where m1 and m2 agree:", [i for i in range(17) if x[i] == 0])
s1, s2, s3 = (siv_encrypt(key, [nonce], m) for m in (m1, m2, m1))
print("SIV for m1:", s1[:16].hex())
print("SIV for m2:", s2[:16].hex())
print("SIV: c1 xor c2 == m1 xor m2:", xor(s1[16:], s2[16:]) == xor(m1, m2))
print("SIV: m1 sent twice gives the same output:", s1 == s3)
```

```text id="siv-reuse-out"
CTR: c1 xor c2 == m1 xor m2: True
CTR: positions where m1 and m2 agree: [0, 1, 2, 3, 5, 6, 7, 8, 9, 10, 11]
SIV for m1: 685fce7f9f9a8981044ae1fcf773d7e9
SIV for m2: b1ba04a06b0589bf027975660140f15d
SIV: c1 xor c2 == m1 xor m2: False
SIV: m1 sent twice gives the same output: True
```

With CTR, an eavesdropper who XORs the two ciphertexts gets the XOR of the plaintexts without knowing the key. The zero bytes of that XOR show exactly where the messages agree, here at 11 of the 17 positions, and anyone who can guess one message reads the other. With AES-SIV the two synthetic IVs are unrelated, so the keystreams are too, and the XOR of the ciphertexts is not the XOR of the plaintexts. The only thing the repeated nonce gave away is in the last line: sending the same message twice produced the same output.

## AES-GCM-SIV {#gcm-siv}

AES-SIV runs AES twice per block, once inside CMAC and once in CTR, and CMAC is a chain that cannot be parallelised. Gueron and Lindell designed AES-GCM-SIV, and RFC 8452 (2019, written with Langley) standardises it. It keeps the SIV idea but builds it from the two operations that modern processors accelerate: the AES instructions (AES-NI on x86) and carry-less multiplication (CLMUL), which computes polynomial products over $GF(2)$. It takes a key-generating key $K$ of 16 or 32 bytes, a 96-bit nonce, a message and associated data, and returns the ciphertext followed by a 16-byte tag. Encryption has three steps.

1. **Per-nonce keys.** Encrypt the blocks $i \,\|\, N$ for $i = 0, 1, 2, 3$, where $i$ is a 32-bit little-endian counter and $N$ the 12-byte nonce, and keep the first 64 bits of each result:

   $$
   \begin{aligned}
   k_{\mathrm{auth}} &= [E_K(0 \,\|\, N)]_{64} \,\|\, [E_K(1 \,\|\, N)]_{64},\\
   k_{\mathrm{enc}} &= [E_K(2 \,\|\, N)]_{64} \,\|\, [E_K(3 \,\|\, N)]_{64}.
   \end{aligned}
   $$

   With a 32-byte $K$, AES-256 is used throughout, and blocks 4 and 5 add another 128 bits so that $k_{\mathrm{enc}}$ is a 256-bit key.
2. **Tag.** Compute $S = \mathrm{POLYVAL}_{k_{\mathrm{auth}}}(A, m)$ over the zero-padded associated data, the zero-padded message and a length block holding the bit lengths of $A$ and $m$. XOR the nonce into the first 12 bytes of $S$, clear the most significant bit of the last byte, and encrypt: $T = E_{k_{\mathrm{enc}}}(S \oplus N)$.
3. **Encryption.** Run AES-CTR with $k_{\mathrm{enc}}$ on $m$, starting from $T$ with the most significant bit of its last byte set to 1. The counter is the first 32 bits of the block, read as a little-endian number, and it wraps around at $2^{32}$.

The tag is the synthetic IV: it is computed from the message and then used as the CTR starting point. One difference from GCM is easy to miss. GCM authenticates the ciphertext, while GCM-SIV authenticates the plaintext, because the tag must exist before encryption starts. The two top bits keep the two uses of $k_{\mathrm{enc}}$ apart: every input to the tag encryption has that bit at 0 and every counter block has it at 1, so the tag computation never uses an AES input that a keystream block also uses.

![AES-GCM-SIV encryption. Key K and nonce N enter a derivation box: AES with key K on blocks i followed by N for i from 0 to 3, keeping the first 8 bytes of each output. Blocks 0 and 1 give k_auth, blocks 2 and 3 give k_enc. On the left, POLYVAL with k_auth over A, m and the lengths; then XOR N, clear the top bit, and AES with k_enc, giving tag T. On the right, m and k_enc enter AES-CTR, which starts from T with its top bit set. The output is c followed by T.](figures/gcm-siv.svg)

*Figure 3. AES-GCM-SIV: fresh keys for every nonce, a POLYVAL tag over the plaintext, and CTR mode started from the tag.*

In code, after the key derivation, encryption is a few lines:

```python id="gcmsiv-core"
def gcmsiv_encrypt(master, nonce, plaintext, ad=b""):
    k_auth, k_enc = derive_keys(master, nonce)
    lengths = (8 * len(ad)).to_bytes(8, "little") + (8 * len(plaintext)).to_bytes(8, "little")
    s = bytearray(polyval(k_auth, pad16(ad) + pad16(plaintext) + lengths))
    for i in range(12):
        s[i] ^= nonce[i]                       # XOR in the nonce
    s[15] &= 0x7F                              # clear the top bit
    tag = encrypt(k_enc, bytes(s))
    return ctr(k_enc, tag, plaintext) + tag
```

The full program reproduces the worked example of RFC 8452, which encrypts "Hello world" with associated data "example", and three of its test vectors: one with a byte of associated data, one with AES-256, and one crafted so that the 32-bit counter wraps around.

<details><summary>Full program: AES-GCM-SIV with the RFC 8452 examples</summary>

```python title="gcmsiv.py"
# AES-GCM-SIV (RFC 8452), for learning only.
from aes import encrypt
from polyval import polyval


def derive_keys(master, nonce):     # per-nonce keys: first 8 bytes of E(i || N)
    half = [encrypt(master, i.to_bytes(4, "little") + nonce)[:8] for i in range(len(master) // 8 + 2)]
    return b"".join(half[:2]), b"".join(half[2:])          # k_auth, k_enc


def pad16(b):
    return b + bytes(-len(b) % 16)


def ctr(k_enc, tag, data):          # counter = tag with top bit set; low 32 bits count up
    block = bytearray(tag)
    block[15] |= 0x80
    n = int.from_bytes(block[:4], "little")
    out = b""
    for i in range(0, len(data), 16):
        block[:4] = ((n + i // 16) % (1 << 32)).to_bytes(4, "little")
        out += bytes(x ^ y for x, y in zip(data[i:i + 16], encrypt(k_enc, bytes(block))))
    return out


def gcmsiv_encrypt(master, nonce, plaintext, ad=b""):
    k_auth, k_enc = derive_keys(master, nonce)
    lengths = (8 * len(ad)).to_bytes(8, "little") + (8 * len(plaintext)).to_bytes(8, "little")
    s = bytearray(polyval(k_auth, pad16(ad) + pad16(plaintext) + lengths))
    for i in range(12):
        s[i] ^= nonce[i]                       # XOR in the nonce
    s[15] &= 0x7F                              # clear the top bit
    tag = encrypt(k_enc, bytes(s))
    return ctr(k_enc, tag, plaintext) + tag


def gcmsiv_decrypt(master, nonce, output, ad=b""):
    c, tag = output[:-16], output[-16:]
    p = ctr(derive_keys(master, nonce)[1], tag, c)
    return p if gcmsiv_encrypt(master, nonce, p, ad)[-16:] == tag else None


if __name__ == "__main__":
    h = bytes.fromhex
    key, nonce = h("ee8e1ed9ff2540ae8f2ba9f50bc2f27c"), h("752abad3e0afb5f434dc4310")
    k_auth, k_enc = derive_keys(key, nonce)
    print("k_auth:", k_auth.hex())
    print("k_enc: ", k_enc.hex())
    out = gcmsiv_encrypt(key, nonce, b"Hello world", b"example")
    print("tag:   ", out[-16:].hex())
    ok = out.hex() == "5d349ead175ef6b1def6fd4fbcdeb7e4793f4a1d7e4faa70100af1"
    print("Hello world:", "matches RFC 8452" if ok else "MISMATCH")
    k1, k2, n0 = h("01" + "00" * 15), h("01" + "00" * 31), h("03" + "00" * 11)
    vectors = [("C.1, 1 byte of AD", k1, n0, h("0200000000000000"), h("01"),
                "1e6daba35669f4273b0a1a2560969cdf790d99759abd1508"),
               ("C.2, AES-256", k2, n0, h("0100000000000000"), b"",
                "c2ef328e5c71c83b843122130f7364b761e0b97427e3df28"),
               ("C.3, counter wraps", bytes(32), bytes(12),
                h("00000000000000000000000000000000" "4db923dc793ee6497c76dcc03a98e108"), b"",
                "f3f80f2cf0cb2dd9c5984fcda908456cc537703b5ba70324a6793a7bf218d3ea"
                "ffffffff000000000000000000000000")]
    for name, k, n, p, a, want in vectors:
        out = gcmsiv_encrypt(k, n, p, a)
        good = out.hex() == want and gcmsiv_decrypt(k, n, out, a) == p
        print(f"{name}:", "matches RFC 8452" if good else "MISMATCH")
```

```text id="gcmsiv-out"
k_auth: 310728d9911f1f3837b24316c3fab9a0
k_enc:  a4c5ae6249963279c100be4d7e2c6edd
tag:    4fbcdeb7e4793f4a1d7e4faa70100af1
Hello world: matches RFC 8452
C.1, 1 byte of AD: matches RFC 8452
C.2, AES-256: matches RFC 8452
C.3, counter wraps: matches RFC 8452
```

</details>

When it runs, the derived keys, the tag and the 27-byte output (11 bytes of ciphertext and 16 of tag) agree with the RFC's worked example. The counter-wrap vector has a tag whose first four bytes are all 0xff, so the second keystream block uses a counter of 0: the toy wraps modulo $2^{32}$ in the low word and leaves the other 96 bits alone, as the standard requires.

### POLYVAL and GHASH {#polyval}

POLYVAL is GHASH's mirror image. Both evaluate a polynomial in $GF(2^{128})$ at the hash key, but they disagree on two conventions. POLYVAL works modulo $x^{128} + x^{127} + x^{126} + x^{121} + 1$ and reads a 16-byte block with the least significant bit of the first byte as the coefficient of $x^0$, which is the little-endian order of x86 processors. GHASH works modulo $x^{128} + x^7 + x^2 + x + 1$, the reverse polynomial, and reads the bits in the opposite order, so a little-endian machine has to byte-swap every block before and after multiplying. POLYVAL's iteration is

$$
S_0 = 0, \qquad S_j = \mathrm{dot}(S_{j-1} \oplus X_j, H),
$$

where $\mathrm{dot}(a, b) = a \cdot b \cdot x^{-128}$. The extra factor $x^{-128}$ matches the way a fast reduction after a carry-less multiply naturally comes out.

The two functions are the same up to bookkeeping. RFC 8452 shows that POLYVAL with key $H$ equals GHASH with key $\mathrm{mulX}(\mathrm{rev}(H))$ applied to the byte-reversed blocks, with the result byte-reversed again; here $\mathrm{rev}$ reverses the 16 bytes and $\mathrm{mulX}$ multiplies by $x$ in GHASH's convention. A library with an optimised GHASH can therefore compute POLYVAL, and code written for POLYVAL saves the byte swaps, which makes it slightly faster on little-endian processors. The program in the box checks the RFC's field example and the identity on its two-block example.

<details><summary>Full program: POLYVAL, GHASH and the identity between them</summary>

```python title="polyval.py"
# POLYVAL (RFC 8452) and GHASH (NIST SP 800-38D) side by side, for learning only.
P = (1 << 128) | (1 << 127) | (1 << 126) | (1 << 121) | 1     # POLYVAL's field polynomial
X_INV_128 = (1 << 127) | (1 << 124) | (1 << 121) | (1 << 114) | 1


def mulmod(a, b):                   # polynomial product modulo P (bit i = coefficient of x^i)
    r = 0
    while b:
        if b & 1:
            r ^= a
        b >>= 1
        a <<= 1
        if a >> 128:
            a ^= P
    return r


def dot(a, b):                      # a * b * x^-128
    return mulmod(mulmod(a, b), X_INV_128)


def polyval(h, data):               # h: 16 bytes, data: a multiple of 16 bytes
    hh, s = int.from_bytes(h, "little"), 0
    for i in range(0, len(data), 16):
        s = dot(s ^ int.from_bytes(data[i:i + 16], "little"), hh)
    return s.to_bytes(16, "little")


R = 0xE1 << 120                     # GHASH reads bits the other way round


def gmul(x, y):                     # SP 800-38D, Algorithm 1
    z, v = 0, y
    for i in range(127, -1, -1):
        if (x >> i) & 1:
            z ^= v
        v = (v >> 1) ^ R if v & 1 else v >> 1
    return z


def ghash(h, data):
    hh, y = int.from_bytes(h, "big"), 0
    for i in range(0, len(data), 16):
        y = gmul(y ^ int.from_bytes(data[i:i + 16], "big"), hh)
    return y.to_bytes(16, "big")


def mulx_ghash(s):                  # multiply by x in GHASH's convention
    v = int.from_bytes(s, "big")
    return ((v >> 1) ^ R if v & 1 else v >> 1).to_bytes(16, "big")


if __name__ == "__main__":
    h = bytes.fromhex
    a, b = int.from_bytes(h("66e94bd4ef8a2c3b884cfa59ca342b2e"), "little"), 0xFF
    ab, d = mulmod(a, b).to_bytes(16, "little").hex(), dot(a, b).to_bytes(16, "little").hex()
    print("a * b      =", ab, "matches RFC 8452" if ab == "37856175e9dc9df26ebc6d6171aa0ae9" else "MISMATCH")
    print("dot(a, b)  =", d, "matches RFC 8452" if d == "ebe563401e7e91ea3ad6426b8140c394" else "MISMATCH")
    H = h("25629347589242761d31f826ba4b757b")
    X = h("4f4f95668c83dfb6401762bb2d01a262" "d1a24ddd2721d006bbe45f20d3c9f362")
    rev = lambda s: s[::-1]
    pv = polyval(H, X)
    via = rev(ghash(mulx_ghash(rev(H)), rev(X[:16]) + rev(X[16:])))
    print("POLYVAL    =", pv.hex(), "matches RFC 8452" if pv.hex() == "f7a3b47b846119fae5b7866cf5e5b77e" else "MISMATCH")
    print("via GHASH  =", via.hex(), "same" if via == pv else "DIFFERENT")
    print("GHASH      =", ghash(H, X).hex(), "matches RFC 8452" if ghash(H, X).hex() == "bd9b3997046731fb96251b91f9c99d7a" else "MISMATCH")
```

```text id="polyval-out"
a * b      = 37856175e9dc9df26ebc6d6171aa0ae9 matches RFC 8452
dot(a, b)  = ebe563401e7e91ea3ad6426b8140c394 matches RFC 8452
POLYVAL    = f7a3b47b846119fae5b7866cf5e5b77e matches RFC 8452
via GHASH  = f7a3b47b846119fae5b7866cf5e5b77e same
GHASH      = bd9b3997046731fb96251b91f9c99d7a matches RFC 8452
```

</details>

<Quiz id="q4" />

## Repeating a nonce with AES-GCM-SIV {#gcm-siv-reuse}

The same experiment as before, now with AES-GCM-SIV and the RFC's key and nonce: two different messages and then the first one again, all under one nonce.

```python title="gcmsiv_reuse.py"
# AES-GCM-SIV with one nonce used three times.
from gcmsiv import derive_keys, gcmsiv_encrypt

key = bytes.fromhex("ee8e1ed9ff2540ae8f2ba9f50bc2f27c")
nonce = bytes.fromhex("752abad3e0afb5f434dc4310")
m1, m2 = b"PAY 0100 TO ALICE", b"PAY 9100 TO MALLO"

c1, c2, c3 = (gcmsiv_encrypt(key, nonce, m) for m in (m1, m2, m1))
print("k_auth, the same for all three:", derive_keys(key, nonce)[0].hex())
print("tag 1:", c1[-16:].hex())
print("tag 2:", c2[-16:].hex())
xc = bytes(a ^ b for a, b in zip(c1, c2))
xm = bytes(a ^ b for a, b in zip(m1, m2))
print("c1 xor c2 == m1 xor m2:", xc[:17] == xm)
print("bytes where c1 and c2 agree:", sum(a == b for a, b in zip(c1[:17], c2[:17])), "of 17")
print("m1 twice gives the same output:", c1 == c3)
```

```text id="gcmsiv-reuse-out"
k_auth, the same for all three: 310728d9911f1f3837b24316c3fab9a0
tag 1: ce07a6d8585fb859577af7825c59f088
tag 2: 597e5e63a56d8485d0b46a565c4222b3
c1 xor c2 == m1 xor m2: False
bytes where c1 and c2 agree: 0 of 17
m1 twice gives the same output: True
```

The derived keys depend only on $K$ and $N$, so a repeated nonce gives the same $k_{\mathrm{auth}}$ and $k_{\mathrm{enc}}$ for every message. The tags still differ, because POLYVAL sees different plaintexts, and since each keystream starts at its own tag, the keystreams differ too. The ciphertexts share no byte here, and their XOR is unrelated to $m_1 \oplus m_2$.

Compare this with GCM under a repeated nonce. There the tag is the GHASH polynomial evaluated at $H$ and masked with one encrypted block that depends only on the key and nonce, so XORing two tags cancels the mask and leaves a known polynomial whose roots include $H$. In GCM-SIV the POLYVAL value never appears in the clear: it passes through AES under $k_{\mathrm{enc}}$ before it becomes the tag. The polynomial relation inside POLYVAL is still there, but it is hidden behind a block cipher, and $k_{\mathrm{auth}}$ stays secret.

> [!DEEPER] Going deeper: why the POLYVAL key changes with every nonce
> In the original GCM-SIV design, the POLYVAL key was taken directly from the master key. Bleichenbacher pointed out that an attacker who chooses the key can then force the POLYVAL key to zero, which makes the tag independent of the message; a system that relied on secret associated data would accept forgeries. The standard AEAD definition does not cover this case, since it assumes an honest key, but RFC 8452 derives both keys from the nonce anyway. The per-nonce keys also buy a better data limit: the security bounds no longer depend on the total amount of data encrypted under $K$ in the birthday way that GCM's do.

<Quiz id="q5" />

## What the second pass costs {#cost}

Nonce-misuse resistance is not free, and the costs decide where it is used.

**Speed.** RFC 8452 counts the work on small machines. With $p$ plaintext blocks and $a$ blocks of associated data, AES-GCM needs $p + 1$ AES calls and $p + a + 1$ field multiplications. AES-GCM-SIV with AES-128 needs $p + 5$ AES calls and the same number of multiplications, and with AES-256 $p + 7$ calls. AES-SIV needs about $2p$ AES calls, $p$ inside CMAC and $p$ in CTR. For a 1 KiB message, $p = 64$, so the counts are 65 for GCM, 69 for GCM-SIV with AES-128 and about 128 for AES-SIV. On large processors parallelism matters more than counts: the RFC reports that GCM-SIV decryption runs within about 5% of GCM's speed for messages of a couple of kilobytes or more, while encryption, which needs the extra pass, runs roughly 20% to 33% slower than GCM (the RFC puts it at about two-thirds of GCM's speed).

**Short messages.** Key derivation costs 4 AES calls with AES-128 and 6 with AES-256, plus a fresh key schedule for $k_{\mathrm{enc}}$. For a 128-byte message, which is 8 blocks, that is already comparable to the encryption itself, and for shorter messages it dominates.

**Length limit.** A single GCM-SIV message may hold at most $2^{36}$ bytes, which is $2^{32}$ blocks or 64 GiB, because the 32-bit counter would wrap around after $2^{32}$ blocks and repeat keystream.

**Buffering.** Encryption must hold the whole message, or read it twice. Decryption produces plaintext before it can check the tag, and RFC 8452 states that an implementation must not release unauthenticated plaintext. A receiver with little memory is tempted to break that rule for large messages, so the RFC advises keeping messages small enough to fit.

**Data per key.** For AES-GCM, and for AES-SIV, the birthday bound caps the total data under one key: to keep an attacker's advantage below $2^{-32}$, at most $2^{48}$ blocks may be encrypted. AES-GCM-SIV's per-nonce keys lift that limit. With random nonces the RFC allows, for the same $2^{-32}$, $2^{32}$ messages of up to 8 GiB each, or $2^{48}$ messages of up to 32 MiB.

**Tooling.** Fewer libraries, protocols and hardware offload engines support AES-GCM-SIV than AES-GCM, so choosing it can mean less support and fewer reviewed implementations.

<Quiz id="q6" />

## Online and offline AEAD {#online-offline}

> [!DEFINITION] Online AEAD
> Encryption is **online** when it can output the ciphertext for every plaintext block the moment that block has been read, in one pass and with a fixed amount of memory. A scheme that has to see the whole message before it outputs any ciphertext is **offline**.

AES-GCM and ChaCha20-Poly1305 are online: the keystream is a function of key and nonce alone, so each block can be encrypted and sent at once, and the tag is finished at the end. AES-SIV and AES-GCM-SIV are offline, because the first ciphertext block depends on the SIV and the SIV depends on the last plaintext byte.

The offline property is forced by misuse resistance itself. Suppose a scheme with a repeated nonce produced its first ciphertext block from the first plaintext block alone. Then two messages that begin with the same block would give ciphertexts that begin with the same block, leaking a shared prefix, which is more than the equality of whole messages that the definition allows. So every fully misuse-resistant scheme must let the first output bit depend on the last input bit.

The consequence is a division of labour. Live streaming, large file transfers and disk-sized data are impractical with SIV schemes, which would have to buffer everything or read it twice. Online AEADs remain the default for high-volume traffic, and the SIV schemes serve short, self-contained messages: key wrapping, tokens, database fields, configuration records and protocol messages that fit comfortably in memory.

> [!DEEPER] Going deeper: long messages in segments
> A long stream can still get some misuse resistance by cutting it into segments, say 64 KiB each, and encrypting each segment as a separate SIV message. The nonce or associated data of each segment must carry its position and a flag that marks the final segment, so that an attacker cannot reorder, drop or truncate segments without detection. Each segment is then misuse-resistant on its own, but equal segments at the same position now leak their equality, which is the price of streaming.

<Quiz id="q7" />

## Key commitment {#key-commitment}

The usual AEAD definitions assume that sender and receiver share one honest key. They say nothing about a ciphertext that decrypts correctly under two different keys, and the common schemes allow it.

> [!DEFINITION] Key commitment
> An AEAD scheme is **key-committing** if it is infeasible to find a ciphertext (with its nonce, associated data and tag) that decrypts successfully under two different keys, to two plaintexts.

AES-GCM, ChaCha20-Poly1305, AES-GCM-SIV and most other standard AEADs are not key-committing. That matters whenever the person who chooses the keys may be the attacker. In end-to-end encrypted messaging, the sender picks the key of each attachment. Dodis, Grubbs, Ristenpart and Woodage (CRYPTO 2018) showed that Facebook Messenger's abuse reporting for attachments, which relied on AES-GCM, could be defeated: a sender could deliver an objectionable image that the recipient could not report, because the reported copy decrypted under a different key to something else. In encrypted file formats the same trick gives one file that opens as a harmless document under one key and as something malicious under another. Albertini, Duong, Gueron, Kölbl, Luykx and Schmieg (USENIX Security 2022) built such AES-GCM files for PDF, Windows executables and medical-image formats.

The attack on GCM needs only linear algebra. For a fixed nonce, the GCM tag is an affine function of each ciphertext block, because GHASH multiplies each block by a power of $H$. With two keys, the difference between the two tags is also affine in any one block. So the attacker fixes every block except one, writes the tag difference as $d_0 \oplus x \cdot c$ for the free block $x$ and some field element $c$, and solves $x = d_0 \cdot c^{-1}$ in $GF(2^{128})$. The program below reads $d_0$ and $c$ off two evaluations of the tag difference, solves for the free block, and checks the result with ordinary GCM decryption under both keys. The first three blocks spell a 48-byte note under key 1.

```python title="two_keys.py"
# One AES-GCM ciphertext that two different keys both accept.
import hashlib
from gcm import gcm_decrypt, keystream, tag
from polyval import gmul

ONE = 1 << 127                             # the field element 1 in GHASH's bit order
def inverse(a):                            # a^(2^128 - 2), square and multiply
    r = ONE
    for bit in bin(2**128 - 2)[2:]:
        r = gmul(gmul(r, r), a) if bit == "1" else gmul(r, r)
    return r

k1, k2, nonce = b"key-for-alice-01", b"key-for-carol-02", bytes(12)
text = b"Lunch is at noon in room 214, see you there. :-)"  # 48 bytes for key 1
head = bytes(a ^ b for a, b in zip(text, keystream(k1, nonce, 48)))
def gap(block):                            # how far apart the two tags are
    c = head + block.to_bytes(16, "big")
    return int.from_bytes(tag(k1, nonce, c), "big") ^ int.from_bytes(tag(k2, nonce, c), "big")
d0 = gap(0)
free = gmul(d0, inverse(d0 ^ gap(ONE)))    # gap is affine in the block: solve gap = 0
ct = head + free.to_bytes(16, "big")
out = ct + tag(k1, nonce, ct)
print("key 1 accepts:", gcm_decrypt(k1, nonce, out)[:48])
print("key 2 accepts:", gcm_decrypt(k2, nonce, out)[:16].hex(), "...")
commit = lambda k: hashlib.sha256(b"commit" + k + nonce).digest()
print("with a key hash sent alongside, key 2 passes:", commit(k2) == commit(k1))
```

```text id="two-keys-out"
key 1 accepts: b'Lunch is at noon in room 214, see you there. :-)'
key 2 accepts: 5543dd2afdc3a8c5d60d669d90f3e9bd ...
with a key hash sent alongside, key 2 passes: False
```

<details><summary>Full program: the toy AES-GCM it uses</summary>

```python title="gcm.py"
# AES-GCM with a 96-bit nonce (NIST SP 800-38D), for learning only.
from aes import encrypt
from polyval import ghash


def pad16(b):
    return b + bytes(-len(b) % 16)


def keystream(key, nonce, n):       # counter blocks 2, 3, ...; block 1 masks the tag
    return b"".join(encrypt(key, nonce + (i + 2).to_bytes(4, "big")) for i in range((n + 15) // 16))[:n]


def tag(key, nonce, ct, ad=b""):
    h = encrypt(key, bytes(16))
    lengths = (8 * len(ad)).to_bytes(8, "big") + (8 * len(ct)).to_bytes(8, "big")
    s = ghash(h, pad16(ad) + pad16(ct) + lengths)
    return bytes(a ^ b for a, b in zip(s, encrypt(key, nonce + (1).to_bytes(4, "big"))))


def gcm_encrypt(key, nonce, pt, ad=b""):
    ct = bytes(a ^ b for a, b in zip(pt, keystream(key, nonce, len(pt))))
    return ct + tag(key, nonce, ct, ad)


def gcm_decrypt(key, nonce, out, ad=b""):
    ct, t = out[:-16], out[-16:]
    if tag(key, nonce, ct, ad) != t:
        return None
    return bytes(a ^ b for a, b in zip(ct, keystream(key, nonce, len(ct))))


if __name__ == "__main__":                 # test cases 1 and 2 of the GCM specification
    z = bytes(16)
    t1 = gcm_encrypt(z, bytes(12), b"").hex()
    t2 = gcm_encrypt(z, bytes(12), z).hex()
    print("test case 1:", "matches" if t1 == "58e2fccefa7e3061367f1d57a4e7455a" else "MISMATCH")
    print("test case 2:", "matches" if t2 == "0388dace60b6a392f328c2b971b2fe78"
          "ab6e47d42cec13bdf53a67b21257bddf" else "MISMATCH")
```

```text id="gcm-out"
test case 1: matches
test case 2: matches
```

</details>

Both keys accept the same 80 bytes. Under key 1 the plaintext is the note followed by one block of junk; under key 2 it is unrelated bytes. Real attacks hide the junk block inside a field that the file format ignores, and with file formats that tolerate leading garbage both decryptions can be meaningful.

![One ciphertext c followed by T leads to two boxes, decrypt with key 1 and decrypt with key 2. Under key 1 the tag is valid and the result is a readable note; under key 2 the tag is valid and the result is different bytes. A box at the bottom gives the fix: send a key hash H(k, N) as well and check it before decrypting, so only the sender's key is accepted.](figures/two-keys.svg)

*Figure 4. Without key commitment one ciphertext can be valid under two keys; a key hash checked before decryption pins it to one.*

There are three kinds of fix.

1. **Send a key commitment.** Attach $h = H(k, N)$, a collision-resistant hash of the key and nonce, and have the receiver check it before decrypting, as the last line of the program does. Two keys that pass the check would be a collision of $H$.
2. **Use a key-committing AEAD.** Bellare and Hoang (EUROCRYPT 2022) gave committing variants of GCM and GCM-SIV and the Hash-then-Encrypt (HtE) transform, and Chan and Rogaway (ESORICS 2022) gave CTX, which makes a nonce-based AEAD committing by hashing a short string into the tag, with no growth in ciphertext length.
3. **Do not expect it from misuse resistance.** GCM-SIV's per-nonce keys do not give commitment. For two keys chosen by the attacker, researchers have built GCM-SIV ciphertexts that are valid under both.

<Quiz id="q8" />

## Defence in depth {#defence-in-depth}

A misuse-resistant scheme still leaks equality, so it does not remove the need to manage nonces. Picture a poll app that encrypts each answer, yes or no, with AES-GCM-SIV and a fixed nonce. Every "yes" ciphertext is identical to every other, so an observer who learns one person's answer learns everyone's. Systems therefore stack several measures.

1. **Counter nonces where one party owns the key.** TLS 1.3 builds each record's nonce from the record's 64-bit sequence number, XORed into a per-connection IV, so a nonce repeats only if the sequence number does.
2. **Large random nonces where state cannot be kept.** With $q$ random 96-bit nonces, the chance that any two collide is about $q^2/2^{97}$. At $q = 2^{32}$ messages that is $2^{-33}$, and NIST's GCM recommendation caps random-nonce GCM at $2^{32}$ messages per key for this reason. For most applications a random 96-bit nonce is enough.
3. **Misuse-resistant schemes where nonces cannot be trusted.** Uncoordinated distributed systems in which many writers share a key, data that is backed up and restored, virtual machines that are cloned, and safety-critical devices that must fail gently are the natural places for AES-SIV or AES-GCM-SIV.
4. **Frequent key rotation.** A new key bounds both the amount of data under one key and the period in which a repeated nonce can do harm.

The three SIV designs compare as follows.

| | AES-SIV | AES-GCM-SIV | Generic SIV |
|---|---|---|---|
| Tag (the SIV) | AES-CMAC | POLYVAL, AES | a PRF |
| Encryption | CTR with AES | CTR with AES | CTR, a block cipher |
| Passes | 2 | 2 | 2 |
| Hardware | AES-NI | AES-NI, CLMUL | depends |
| Key sizes | 256, 384, 512 bits | 128, 256 bits | varies |
| Nonce | any, or none | 96 bits | varies |
| Source | RFC 5297 | RFC 8452 | Rogaway, Shrimpton 2006 |

All three share one idea: compute an IV from the message with a PRF, and use it both as the tag and as the CTR starting point.

## A last exercise: backups with and without SIV {#last-exercise}

A backup tool splits a 1 GiB disk image into 4 KiB blocks and encrypts each block with a key that never changes. It takes a backup every night, and the block's position is the only input that varies apart from the data. An attacker collects two nightly backups. Compare what the attacker learns if the tool uses (a) AES-GCM with the block position as the nonce, and (b) AES-SIV with the block position as associated data and no nonce.

> [!SOLUTION] Show solution
> 1. The image has $2^{30}/2^{12} = 2^{18}$ blocks, so each backup holds 262,144 encrypted blocks, and every position is encrypted once per night under the same key.
> 2. With AES-GCM, position $i$ uses nonce $i$ every night, so two nights reuse every nonce. For each changed block, the XOR of the two ciphertexts is the XOR of the two plaintexts, and the two tags let the attacker recover $H$ and forge blocks. Confidentiality and integrity both fail.
> 3. With AES-SIV, a block whose content is the same on both nights gives the same ciphertext, so the attacker learns which blocks changed. A changed block gets a new synthetic IV, so its two ciphertexts are unrelated. Equal content at two different positions gives different ciphertexts, because the position is part of the input to S2V.
> 4. The attacker therefore learns the pattern of changed blocks from (b) and nothing more, while (a) gives away content and authenticity. If even the change pattern is sensitive, the tool needs a fresh random nonce for every block every night, at the cost of storing a 12-byte nonce with each block, or a new key for every backup.

Several constructions in this chapter rested on hash-like functions: a PRF that compresses a whole message to one block, a key hash $H(k, N)$ that must resist collisions. The next chapter, on [hash functions and the Merkle-Damgård construction](/hash-functions-and-merkle-damgard), starts the study of those functions in their own right, beginning with the birthday attack that set the $2^{48}$-block limit above.

## Sources {#sources}

- P. Rogaway and T. Shrimpton, "A Provable-Security Treatment of the Key-Wrap Problem", EUROCRYPT 2006 (the SIV construction).
- D. Harkins, RFC 5297, "Synthetic Initialization Vector (SIV) Authenticated Encryption Using the Advanced Encryption Standard (AES)", 2008.
- S. Gueron, A. Langley and Y. Lindell, RFC 8452, "AES-GCM-SIV: Nonce Misuse-Resistant Authenticated Encryption", 2019.
- H. Böck, A. Zauner, S. Devlin, J. Somorovsky and P. Jovanovic, "Nonce-Disrespecting Adversaries: Practical Forgery Attacks on GCM in TLS", USENIX WOOT 2016.
- Y. Dodis, P. Grubbs, T. Ristenpart and J. Woodage, "Fast Message Franking: From Invisible Salamanders to Encryptment", CRYPTO 2018.
- A. Albertini, T. Duong, S. Gueron, S. Kölbl, A. Luykx and S. Schmieg, "How to Abuse and Fix Authenticated Encryption Without Key Commitment", USENIX Security 2022.
- M. Bellare and V. T. Hoang, "Efficient Schemes for Committing Authenticated Encryption", EUROCRYPT 2022; J. Chan and P. Rogaway, "On Committing Authenticated-Encryption", ESORICS 2022.
- NIST SP 800-38B (CMAC) and SP 800-38D (GCM); RFC 4493 (AES-CMAC test vectors); RFC 8446 (TLS 1.3).
