---
title: "Combining Encryption and Authentication"
slug: "combining-encryption-and-authentication"
date: "2026-12-24"
updated: "2026-12-24"
description: "Why encrypting first and then computing a MAC over the ciphertext, with independent keys, gives chosen-ciphertext security; how AES-GCM follows the same plan in a single pass; and the six mistakes behind two decades of broken secure channels."
tags: [cryptography, encrypt-then-mac, authenticated-encryption, aead, ind-cca, lucky-thirteen, timing-attacks, domain-separation]
series: "cryptography"
series_order: 30
teaches: [crypto-etm-cca-theorem, crypto-etm-game-hopping-proof, crypto-suf-cma-for-etm, crypto-composition-key-independence, crypto-same-key-cbc-mac-counterexample, crypto-hkdf-key-separation, crypto-aead-unified-view, crypto-gcm-as-encrypt-then-mac, crypto-single-pass-aead-cost, crypto-when-generic-composition, crypto-mac-then-encrypt-failures, crypto-encrypt-and-mac-leakage, crypto-early-exit-tag-forgery, crypto-constant-time-compare, crypto-cross-protocol-key-reuse, crypto-domain-separation, crypto-authenticate-all-context, crypto-authentication-failure-timeline, crypto-misuse-resistant-aead-api]
mentions: [encrypt-then-mac, generic-composition, aead-definition, aead-api-design, ind-cpa, ind-cca, suf-cma, int-ctxt, hmac, hkdf, cbc-mac, carter-wegman-mac, aes-gcm, ghash, gcm-nonce-reuse, padding-oracle-attack, lucky-thirteen, beast-attack, poodle, drown, wep, tls-1-3]
prerequisites: [counter-mode-and-malleability, aes-gcm-and-chacha20-poly1305, macs-and-hmac, cbc-mac-cmac-and-polynomial-macs, indistinguishability-and-unforgeability, reduction-proofs]
merged_from: []
---

A cipher that is secure against chosen-plaintext attacks hides what a message says, and a MAC detects any change to it. A secure channel needs both properties at once, and the earlier chapters left open how to join the two. The order of the steps, the choice of keys and even the way a program compares two tags decide whether the result is secure. This chapter proves that one particular order works, shows that AES-GCM is that order packed into a single algorithm, and then goes through the six mistakes that broke real protocols.

The three orders were introduced in [the chapter on counter mode](/counter-mode-and-malleability#compositions), MACs in [the HMAC chapter](/macs-and-hmac) and [the chapter on block-cipher and polynomial MACs](/cbc-mac-cmac-and-polynomial-macs), and GCM in [its own chapter](/aes-gcm-and-chacha20-poly1305). The Python programs are small models written for learning and checked against published test vectors; real systems should use a vetted cryptographic library.

## Three orders and the MACs behind them {#three-orders}

Take an encryption scheme $(\mathrm{Enc}, \mathrm{Dec})$ that is IND-CPA secure and a MAC $(\mathrm{Mac}, \mathrm{Vrfy})$, with keys $k_1$ and $k_2$. There are three natural ways to combine them.

- **Encrypt-then-MAC (EtM).** Compute $c \leftarrow \mathrm{Enc}_{k_1}(m)$ and $t = \mathrm{Mac}_{k_2}(c)$, and send $(c, t)$. The receiver first checks $\mathrm{Vrfy}_{k_2}(c, t)$. If the check fails it returns the error symbol $\bot$ and stops; otherwise it returns $\mathrm{Dec}_{k_1}(c)$.
- **MAC-then-encrypt (MtE).** Compute $t = \mathrm{Mac}_{k_2}(m)$, then $c = \mathrm{Enc}_{k_1}(m \,\|\, t)$, and send $c$. The receiver must decrypt before it can see the tag.
- **Encrypt-and-MAC (E&M).** Compute $c = \mathrm{Enc}_{k_1}(m)$ and $t = \mathrm{Mac}_{k_2}(m)$ and send them side by side. The tag is computed over the plaintext and travels in the clear.

The difference that matters most shows up at the receiver. In EtM the first thing that touches an incoming message is the MAC check, and a forged message is thrown away before any decryption or padding code sees it. In MtE the receiver decrypts, removes padding and only then verifies, so code that runs on attacker-chosen bytes gets a chance to behave differently on them. E&M has the same weakness, since its tag covers the plaintext and the receiver must decrypt to check it.

![Two receiver pipelines, one above the other. Encrypt-then-MAC: the pair c, t enters a box "verify tag with k2"; an arrow marked "fails" goes down to "reject", and an arrow marked "passes" goes right to "decrypt with k1" and then to m. MAC-then-encrypt: c enters "decrypt with k1", then "strip padding", then "verify tag with k2", then m; a bracket under the first two boxes reads "runs on unauthenticated bytes".](figures/receiver-order.svg)

*Figure 1. What the receiver does first. Encrypt-then-MAC verifies before anything else runs; MAC-then-encrypt decrypts and unpads attacker-chosen data before the tag is checked.*

Any MAC from the previous chapters can play the role of $\mathrm{Mac}$. They come in three families, which differ in the assumption their security rests on.

| Family | Examples | Security rests on |
|---|---|---|
| Hash-based | HMAC, KMAC | the keyed hash behaving as a pseudorandom function |
| Block-cipher based | CBC-MAC, CMAC, PMAC | the block cipher being a pseudorandom permutation |
| Polynomial (Carter-Wegman) | Poly1305, GHASH, VMAC | universal hashing, plus a one-time mask per nonce |

<Quiz id="q1" />

## Encrypt-then-MAC is chosen-ciphertext secure {#etm-theorem}

In the chosen-ciphertext game (IND-CCA) the adversary $A$ can ask for encryptions of messages of its choice and for decryptions of any ciphertext except the challenge. It submits two messages $m_0, m_1$, receives the encryption of $m_b$ for a hidden bit $b$, and wins if it outputs $b$. Its advantage is

$$
\mathrm{Adv}(A) = \bigl|\, 2 \Pr[A \text{ outputs } b] - 1 \,\bigr| .
$$

A MAC is **strongly unforgeable** (SUF-CMA) if, after seeing tags on messages of its choice, no efficient adversary, given a tag oracle and a verification oracle that says whether a pair $(x, t)$ is valid, can submit a valid pair $(x, t)$ that the tag oracle did not give it. The ordinary notion, EUF-CMA, only asks that $x$ be a new message; SUF-CMA also counts a new tag on an old message as a forgery. With a single final forgery attempt instead of a verification oracle, the reduction below would guess which decryption query is the first forgery and lose a factor equal to the number of decryption queries.

> [!THEOREM] Encrypt-then-MAC (Bellare and Namprempre)
> If $\mathrm{Enc}$ is IND-CPA secure, $\mathrm{Mac}$ is SUF-CMA secure and $k_1, k_2$ are independent, then Encrypt-then-MAC is IND-CCA secure. For every IND-CCA adversary $A$ there are adversaries $B_1$ against the MAC and $B_2$ against the cipher, running in about the same time, with
> $$
> \begin{aligned}
> \mathrm{Adv}^{\text{cca}}(A) \le{} & 2\,\mathrm{Adv}^{\text{suf}}(B_1)\\
> & + \mathrm{Adv}^{\text{cpa}}(B_2).
> \end{aligned}
> $$

Bellare and Namprempre published the analysis of all three orders at ASIACRYPT 2000, with a journal version in 2008. The bound is often quoted as $2\,\mathrm{Adv}^{\text{cpa}} + 2\,\mathrm{Adv}^{\text{suf}}$, which is a slightly looser form of the same statement. Either way, both terms are negligible when the parts are secure.

The proof is a **game hop**: two games that differ in one small way, and an argument that the adversary cannot tell them apart.

![Three boxes stacked vertically. Game 0, the real IND-CCA game, where the decryption oracle verifies and then decrypts. An arrow down, labelled: the games differ only on event F, when A submits a valid new pair, which is a forgery for B1. Game 1, where decryption answers bottom to every pair the challenger did not produce. An arrow down, labelled: B2 holds k2 itself and simulates everything with its CPA oracle. Game 2, an IND-CPA game for B2. At the bottom, the bound on the CCA advantage of A.](figures/game-hops.svg)

*Figure 2. The two hops in the proof. Each gap between neighbouring games is paid for by one of the two assumptions.*

> [!PROOF]
> **Game 0** is the IND-CCA game exactly as defined. Its challenger records every pair $(c, t)$ it hands out, together with the plaintext, in a table.
>
> **Game 1** changes one rule. A decryption query for a pair in the table is answered from the table, which tells $A$ nothing it did not already know. Every other query is answered with $\bot$ without looking at it.
>
> Let $F$ be the event that $A$ submits a pair outside the table that passes $\mathrm{Vrfy}_{k_2}$. Until $F$ happens the two games behave identically, so $\bigl|\Pr[W_0] - \Pr[W_1]\bigr| \le \Pr[F]$, where $W_i$ is the event that $A$ wins Game $i$.
>
> **The forger $B_1$.** $B_1$ chooses $k_1$ and the bit $b$ itself and runs $A$. For an encryption query it computes $c = \mathrm{Enc}_{k_1}(m)$ and asks its MAC oracle for $t$. For a decryption query outside the table it asks its verification oracle; the first pair that verifies is output as the forgery. That pair differs from every oracle answer, although its $c$ may be an old ciphertext with a new tag, which is a forgery only in the strong sense. Hence $\Pr[F] \le \mathrm{Adv}^{\text{suf}}(B_1)$.
>
> **The CPA adversary $B_2$.** In Game 1 the decryption oracle can be simulated without $k_1$. $B_2$ chooses $k_2$ itself, gets ciphertexts from its own encryption oracle, adds the tags, answers decryption queries from the table or with $\bot$, forwards the challenge and outputs whatever $A$ outputs. It wins exactly when $A$ wins Game 1, so $\bigl|2\Pr[W_1] - 1\bigr| = \mathrm{Adv}^{\text{cpa}}(B_2)$. This last game, with only the encryption oracle left, is Game 2 in Figure 2.
>
> Combining the two steps with the triangle inequality,
> $$
> \begin{aligned}
> \mathrm{Adv}^{\text{cca}}(A) &= \bigl|2\Pr[W_0] - 1\bigr| \\
> &\le 2\bigl|\Pr[W_0] - \Pr[W_1]\bigr| \\
> &\quad + \bigl|2\Pr[W_1] - 1\bigr| \\
> &\le 2\,\mathrm{Adv}^{\text{suf}}(B_1) \\
> &\quad + \mathrm{Adv}^{\text{cpa}}(B_2).
> \end{aligned}
> $$

The same argument shows **integrity of ciphertexts**: an adversary cannot make the receiver accept any ciphertext the sender never produced, because that is exactly the event $F$.

**Why strong unforgeability is needed.** Start with a secure MAC and append one extra bit to every tag that the verifier ignores. Forging a tag on a new message is as hard as before, so the MAC is still EUF-CMA. In the IND-CCA game, though, the adversary receives the challenge $(c^*, t^* \| \beta)$, flips the last bit and asks for the decryption of $(c^*, t^* \| \bar\beta)$. That pair differs from the challenge, so the oracle must answer it, and it answers with $m_b$. The adversary wins every time. With SUF-CMA such a pair counts as a forgery, and the theorem rules it out.

<Quiz id="q2" />

## Two jobs need two keys {#independent-keys}

The theorem assumes that $k_1$ and $k_2$ are independent. Using one key for both looks harmless when each part is secure on its own, but the proof breaks at the reductions: $B_1$ needs $k_1$ to answer encryption queries, and it does not have it if $k_1$ is the MAC key it is trying to attack. A small example shows that the scheme itself can break, too.

Let $E_k$ be a block cipher on 16-byte blocks. Encrypt a one-block message as

$$
\mathrm{Enc}_k(m) = \bigl(r,\; E_k(r) \oplus m\bigr),
$$

with a fresh random block $r$ for each message. This scheme is IND-CPA secure. For the MAC, take CBC-MAC over the two ciphertext blocks $(r, c)$; at a fixed length of two blocks, CBC-MAC is a secure MAC. With the same key $k$ for both, the tag is

$$
\begin{aligned}
t &= E_k\bigl(E_k(r) \oplus c\bigr) \\
  &= E_k\bigl(E_k(r) \oplus E_k(r) \oplus m\bigr) = E_k(m).
\end{aligned}
$$

The random $r$ cancels, and the tag is the block cipher applied directly to the message. Equal plaintexts give equal tags, so the combined scheme is not even IND-CPA: an eavesdropper sees every repeated message. The program below runs the example with AES, once with one shared key and once with a separate MAC key.

```python title="same_key.py"
from aes import AES                      # AES-128 from FIPS 197, checked on import
xor = lambda a, b: bytes(x ^ y for x, y in zip(a, b))

def enc(E, r, m):                         # one-block CPA-secure scheme: (r, E(r) xor m)
    return r, xor(E(r), m)

def cbc_mac(E, blocks):                   # CBC-MAC with a zero IV
    t = bytes(16)
    for b in blocks:
        t = E(xor(t, b))
    return t

E1, E2 = AES(b"one key for both"), AES(b"a separate key!!")
m = b"ATTACK AT DAWN!!"
for r in (bytes(16), bytes([7]) * 16):    # two different random-looking r
    r, c = enc(E1, r, m)
    same = cbc_mac(E1, [r, c])            # MAC key = encryption key
    apart = cbc_mac(E2, [r, c])           # independent MAC key
    print("c =", c.hex()[:12], "same-key tag =", same.hex()[:12],
          "separate-key tag =", apart.hex()[:12])
print("same-key tag equals E_k(m):", same == E1(m))
```

```text id="same-key-out"
c = 12fdda9a1bee same-key tag = 9ca360c7918b separate-key tag = ebe77aa07a45
c = a12ec35a91fd same-key tag = 9ca360c7918b separate-key tag = 0372cc1e707a
same-key tag equals E_k(m): True
```

The two ciphertexts differ, as a randomized cipher's should, but the shared-key tags are identical and equal to $E_k(m)$. With a separate key the tags differ, because $r$ no longer cancels. The AES module the program imports is listed below.

<details><summary>Full program: the AES module</summary>

```python title="aes.py"
# AES-128 block encryption written from FIPS 197, for learning only.
# The S-box is computed (inverse in GF(2^8), then the affine map), not copied.

def xtime(a):                         # multiply by x in GF(2^8)
    a <<= 1
    return a ^ 0x11B if a & 0x100 else a


def gmul(a, b):
    r = 0
    while b:
        if b & 1:
            r ^= a
        a, b = xtime(a), b >> 1
    return r


def sbox_entry(x):
    inv = next((y for y in range(1, 256) if gmul(x, y) == 1), 0)
    rot = lambda v, n: ((v << n) | (v >> (8 - n))) & 0xFF
    return inv ^ rot(inv, 1) ^ rot(inv, 2) ^ rot(inv, 3) ^ rot(inv, 4) ^ 0x63


SBOX = [sbox_entry(x) for x in range(256)]


def expand(key):                      # 16-byte key -> 11 round keys of 16 bytes
    w, rcon = [list(key[i:i + 4]) for i in range(0, 16, 4)], 1
    for i in range(4, 44):
        t = list(w[i - 1])
        if i % 4 == 0:
            t = [SBOX[b] for b in t[1:] + t[:1]]
            t[0] ^= rcon
            rcon = xtime(rcon)
        w.append([a ^ b for a, b in zip(w[i - 4], t)])
    return [sum(w[4 * r:4 * r + 4], []) for r in range(11)]


def encrypt_block(rk, block):         # rk from expand(); state in column order
    s = [b ^ k for b, k in zip(block, rk[0])]
    for r in range(1, 11):
        s = [SBOX[b] for b in s]
        s = [s[(i + 4 * (i % 4)) % 16] for i in range(16)]          # ShiftRows
        if r < 10:                                                  # MixColumns
            m = []
            for c in range(4):
                a = s[4 * c:4 * c + 4]
                m += [gmul(a[i], 2) ^ gmul(a[(i + 1) % 4], 3) ^ a[(i + 2) % 4] ^ a[(i + 3) % 4]
                      for i in range(4)]
            s = m
        s = [b ^ k for b, k in zip(s, rk[r])]
    return bytes(s)


class AES:
    def __init__(self, key):
        self.rk = expand(key)

    def __call__(self, block):
        return encrypt_block(self.rk, block)


# FIPS 197, Appendix C.1: AES-128 example vector
assert AES(bytes(range(16)))(bytes.fromhex("00112233445566778899aabbccddeeff")).hex() \
    == "69c4e0d86a7b0430d8cdb78070b4c55a"
```

</details>

The example is contrived, but the theorem has to cover every secure cipher and every secure MAC, contrived ones included. Two keys cost nothing if both come from one master secret through a key derivation function. With HKDF, from [the HMAC chapter](/macs-and-hmac), the two keys are expansions of one pseudorandom key under different labels:

$$
\begin{aligned}
k_1 &= \text{HKDF-Expand}(\mathrm{PRK}, \texttt{"enc"}, L_1),\\
k_2 &= \text{HKDF-Expand}(\mathrm{PRK}, \texttt{"mac"}, L_2).
\end{aligned}
$$

Because HMAC is a pseudorandom function, outputs under different labels look like independent random strings, which is what the theorem needs.

```python title="hkdf_keys.py"
import hashlib, hmac

def extract(salt, ikm):                   # HKDF-Extract, RFC 5869
    return hmac.new(salt, ikm, hashlib.sha256).digest()

def expand(prk, info, length):            # HKDF-Expand: T1 || T2 || ...
    out, t, i = b"", b"", 1
    while len(out) < length:
        t = hmac.new(prk, t + info + bytes([i]), hashlib.sha256).digest()
        out, i = out + t, i + 1
    return out[:length]

# RFC 5869, test case 1
prk = extract(bytes(range(13)), b"\x0b" * 22)
okm = expand(prk, bytes(range(0xf0, 0xfa)), 42)
assert okm.hex() == ("3cb25f25faacd57a90434f64d0362f2a2d2d0a90"
                     "cf1a5a4c5db02d56ecc4c5bf34007208d5b887185865")
print("RFC 5869 test case 1 passes")

master = extract(b"demo salt", b"one shared secret from a key exchange")
k_enc = expand(master, b"myapp v1 enc", 16)   # AES-128 key
k_mac = expand(master, b"myapp v1 mac", 32)   # HMAC-SHA-256 key
print("k_enc =", k_enc.hex()[:16], "...")
print("k_mac =", k_mac.hex()[:16], "...")
```

```text id="hkdf-out"
RFC 5869 test case 1 passes
k_enc = f4e5385be3f50eb3 ...
k_mac = bbeb263aab617994 ...
```

The labels also carry an application name and a version, which matters for [mistake 5](#nonce-keys-context). Dedicated AEAD schemes do the same derivation inside: GCM computes its hash key from the cipher key, and ChaCha20-Poly1305 derives a fresh Poly1305 key for every nonce.

<Quiz id="q3" />

## AES-GCM is encrypt-then-MAC {#gcm-as-etm}

An **authenticated encryption scheme with associated data** (AEAD) folds the cipher and the MAC into one algorithm with the interface

$$
c \leftarrow \mathrm{Enc}(k, N, A, m),
$$

where $N$ is a nonce and $A$ is associated data, such as a packet header, that is authenticated but sent in the clear. Decryption returns $m$ or $\bot$. Looked at from the MAC side, AES-GCM is Encrypt-then-MAC with both keys derived from one AES key $k$:

1. The hash key is $H = E_k(0^{128})$, the encryption of the all-zero block.
2. With a 96-bit nonce, the first counter block is $J_0 = N \,\|\, 0^{31}1$.
3. The message is encrypted in counter mode, starting from the block after $J_0$.
4. The tag is
$$
\begin{aligned}
t ={} & \mathrm{GHASH}_H\bigl(A, C, \mathrm{len}(A), \mathrm{len}(C)\bigr)\\
& \oplus E_k(J_0).
\end{aligned}
$$

Step 4 is a Carter-Wegman MAC. GHASH is a polynomial hash evaluated at the secret point $r = H$, and $F_k(N) = E_k(J_0)$ is the pseudorandom pad that hides its output, one fresh pad per nonce. The MAC is computed over the ciphertext and the associated data, so the order is Encrypt-then-MAC.

![Three AES boxes under the same key k. The left one encrypts the zero block and gives the hash key H. The middle one encrypts the counters after J0; its keystream is XORed with m to give the ciphertext C, labelled encrypt (CTR). The right one encrypts J0, which is the nonce N followed by 0...01, and gives the mask. Below, a box "GHASH at point H, over A, C and the lengths" takes H and C; its output is XORed with the mask to give the tag t. The bottom part is labelled MAC (Carter-Wegman).](figures/gcm-etm.svg)

*Figure 3. AES-GCM drawn as encrypt-then-MAC. One AES key supplies the counter-mode keystream, the GHASH point $H$ and the per-nonce mask.*

The program below writes GCM's sealing step in exactly these four steps and checks the result against a published test case.

```python id="gcm-seal"
def gcm_seal(key, nonce, ad, m):          # one key in, two jobs inside
    E = AES(key)
    H = E(bytes(16))                      # MAC key: the point r = H
    j0 = nonce + b"\x00\x00\x00\x01"      # 96-bit nonce, then 0...01
    c = ctr(E, j0, m)                     # step 1: encrypt
    mask = E(j0)                          # F_k(N): a fresh pad per nonce
    tag = xor(ghash(H, ad, c), mask)      # step 2: Wegman-Carter MAC of (A, C)
    return c, tag

# NIST GCM test case 4 (AES-128, 60-byte plaintext, 20-byte associated data)
K = bytes.fromhex("feffe9928665731c6d6a8f9467308308")
N = bytes.fromhex("cafebabefacedbaddecaf888")
A = bytes.fromhex("feedfacedeadbeeffeedfacedeadbeefabaddad2")
P = bytes.fromhex("d9313225f88406e5a55909c5aff5269a86a7a9531534f7da2e4c303d"
                  "8a318a721c3c0c95956809532fcf0e2449a6b525b16aedf5aa0de657"
                  "ba637b39")
C = ("42831ec2217774244b7221b784d0d49ce3aa212f2c02a4e035c17e23"
     "29aca12e21d514b25466931c7d8f6a5aac84aa051ba30b396a0aac97"
     "3d58e091")
c, t = gcm_seal(K, N, A, P)
print("ciphertext", c.hex()[:16], "...", len(c), "bytes, as published:", c.hex() == C)
print("tag       ", t.hex(), "as published:", t.hex() == "5bc94fbc3221a5db94fae95ae7121a47")
```

```text id="gcm-out"
ciphertext 42831ec221777424 ... 60 bytes, as published: True
tag        5bc94fbc3221a5db94fae95ae7121a47 as published: True
```

<details><summary>Full program: GCM with its GHASH and counter mode</summary>

```python title="gcm_etm.py"
# AES-128-GCM written as encrypt-then-MAC, from NIST SP 800-38D. For learning only.
from aes import AES

def xor(a, b):
    return bytes(x ^ y for x, y in zip(a, b))

def gf_mul(x, y):                         # multiply in GF(2^128), GCM bit order
    r, R = 0, 0xE1 << 120
    for i in range(127, -1, -1):
        if (y >> i) & 1:
            r ^= x
        x = (x >> 1) ^ R if x & 1 else x >> 1
    return r

def ghash(H, ad, c):                      # polynomial in H over A, C and their lengths
    pad = lambda s: s + bytes(-len(s) % 16)
    data = pad(ad) + pad(c) + (8 * len(ad)).to_bytes(8, "big") + (8 * len(c)).to_bytes(8, "big")
    h, y = int.from_bytes(H, "big"), 0
    for i in range(0, len(data), 16):
        y = gf_mul(y ^ int.from_bytes(data[i:i + 16], "big"), h)
    return y.to_bytes(16, "big")

def ctr(E, j0, m):                        # counter mode, counters J0+1, J0+2, ...
    n = int.from_bytes(j0, "big")
    ks = b"".join(E(((n & ~0xFFFFFFFF) | ((n + i) & 0xFFFFFFFF)).to_bytes(16, "big"))
                  for i in range(1, len(m) // 16 + 2))
    return xor(m, ks)

def gcm_seal(key, nonce, ad, m):          # one key in, two jobs inside
    E = AES(key)
    H = E(bytes(16))                      # MAC key: the point r = H
    j0 = nonce + b"\x00\x00\x00\x01"      # 96-bit nonce, then 0...01
    c = ctr(E, j0, m)                     # step 1: encrypt
    mask = E(j0)                          # F_k(N): a fresh pad per nonce
    tag = xor(ghash(H, ad, c), mask)      # step 2: Wegman-Carter MAC of (A, C)
    return c, tag

# NIST GCM test case 4 (AES-128, 60-byte plaintext, 20-byte associated data)
K = bytes.fromhex("feffe9928665731c6d6a8f9467308308")
N = bytes.fromhex("cafebabefacedbaddecaf888")
A = bytes.fromhex("feedfacedeadbeeffeedfacedeadbeefabaddad2")
P = bytes.fromhex("d9313225f88406e5a55909c5aff5269a86a7a9531534f7da2e4c303d"
                  "8a318a721c3c0c95956809532fcf0e2449a6b525b16aedf5aa0de657"
                  "ba637b39")
C = ("42831ec2217774244b7221b784d0d49ce3aa212f2c02a4e035c17e23"
     "29aca12e21d514b25466931c7d8f6a5aac84aa051ba30b396a0aac97"
     "3d58e091")
c, t = gcm_seal(K, N, A, P)
print("ciphertext", c.hex()[:16], "...", len(c), "bytes, as published:", c.hex() == C)
print("tag       ", t.hex(), "as published:", t.hex() == "5bc94fbc3221a5db94fae95ae7121a47")
```

</details>

**How much a key can protect.** Seen this way, GCM's security bound is the Carter-Wegman bound. For $q$ messages of at most $\ell$ blocks each, an adversary's advantage is at most about

$$
\varepsilon_{\text{PRP}} + \frac{q\ell + q^2}{2^{128}},
$$

where $\varepsilon_{\text{PRP}}$ is the advantage against AES as a pseudorandom permutation. The $q\ell$ term grows with message length because a longer message is a higher-degree polynomial in $H$, which has more roots that a forgery can hit; the $q^2$ term is the birthday bound on the counter blocks. With $q = 2^{32}$ messages of $\ell = 2^{16}$ blocks (one mebibyte each), the second term is about $2^{-64}$. As $q$ approaches $2^{64}$, it approaches 1, and the guarantee is gone.

<Quiz id="q4" />

## One pass or two {#single-pass}

If Encrypt-then-MAC is secure, why build AEAD modes at all? There are four practical reasons.

1. **One key.** The caller manages a single key, and the scheme separates the internal keys itself.
2. **One pass over the data.** GCM can encrypt a block and feed the resulting ciphertext block straight into GHASH, so each byte is read from memory once. A generic composition encrypts the whole message and then reads it again for the MAC.
3. **Fewer ways to get it wrong.** The order, the key separation and the coverage of the tag are fixed by the algorithm instead of by each application.
4. **Associated data built in.** Headers that must be readable in transit are authenticated through $A$, with no ad hoc encoding by the caller.

Count the work for a message of 1 KiB, which is 1024 bytes, or 64 AES blocks. Counter mode with HMAC-SHA-256 calls AES 64 times. HMAC then hashes a 64-byte key block, the 1024 ciphertext bytes and at least 9 bytes of padding in the inner hash, which is 18 compressions, and a key block plus the 32-byte inner digest in the outer hash, 2 more. That makes 84 block-function calls, and the data passes through memory twice. GCM makes the same 64 AES calls and 64 multiplications in $GF(2^{128})$, one per ciphertext block, plus one multiplication for the length block and one AES call for the mask, all in a single pass.

Generic composition is still the right tool in some places:

- when a regulation or a certification fixes the cipher and the MAC as separate approved algorithms;
- when the MAC must cover context that the AEAD's associated data cannot easily carry, such as a connection identifier kept outside the record;
- in legacy protocols, for example the TLS 1.2 cipher suites that use HMAC;
- when only authentication is wanted, where a standalone MAC is simpler than an AEAD with an empty message.

<Quiz id="q5" />

## Mistakes 1 and 2: the wrong order {#wrong-order}

**Mistake 1: MAC-then-encrypt.** The receiver must decrypt before it can verify, so every forged ciphertext runs through decryption and padding removal, and any difference in how these steps fail can leak. Krawczyk showed in 2001 that MtE is secure with some specific ciphers, but no proof covers every IND-CPA cipher, and the implementations that followed showed how fragile the specific proofs are.

TLS up to version 1.2 uses MtE with CBC. The sender computes

$$
\tau = \mathrm{HMAC}\bigl(k_2,\; \mathrm{seq} \,\|\, \mathrm{header} \,\|\, m\bigr)
$$

over an 8-byte sequence number, a 5-byte header and the record, then encrypts $m \,\|\, \tau \,\|\, \mathrm{pad}$. The receiver decrypts, checks the padding, removes it, removes the tag and verifies it. Once [the padding oracle](/ecb-cbc-and-classical-modes#padding-oracle) was fixed by sending the same error for every failure, AlFardan and Paterson's **Lucky Thirteen** attack (2013) used time instead. The HMAC input is shorter by the length of the padding, so the number of hash compressions, and with it the running time, depends on what the padding looked like. The program at the end of this section counts SHA-1 calls for a 64-byte decrypted record that carries a 20-byte HMAC-SHA-1 tag. A record with bad padding is treated as if it had none, as the implementations of the time did.

| Last plaintext bytes | Padding | Bytes under the MAC | SHA-1 calls |
|---|---|---|---|
| anything invalid | bad | 57 | 5 |
| 00 | valid | 56 | 5 |
| 01 01 | valid | 55 | 4 |
| 02 02 02 | valid | 54 | 4 |

A record whose plaintext ends in 01 01 is processed one compression faster than a record with bad padding. The difference is a microsecond or two, small but measurable across a network with enough repetitions. The attacker XORs a guess into the ciphertext block before the target block, which changes the corresponding plaintext bytes, and watches for the faster answer. When it comes, the altered bytes decrypted to valid padding, and the attacker knows exactly what the original plaintext bytes were. Repeating the process recovers the plaintext byte by byte. The 13 bytes of sequence number and header are what place the boundary of 55 bytes, the most that fits in one SHA-1 block after its 9 bytes of padding, at a point the attacker can reach.

<details><summary>Full program: counting hash calls in a TLS CBC record</summary>

```python title="lucky13.py"
# How long a TLS 1.2 CBC receiver hashes, for a 64-byte decrypted record.
# MAC-then-encode-then-encrypt: record = m || HMAC-SHA-1 tag (20 bytes) || padding.
from math import ceil

HEADER, TAG, BLOCK = 13, 20, 64        # seq number + header, SHA-1 tag, SHA-1 block

def compressions(n):                   # SHA-1 calls for HMAC over HEADER + n bytes
    inner = 1 + ceil((HEADER + n + 9) / BLOCK)     # key block, then data and padding
    outer = 1 + ceil((TAG + 9) / BLOCK)            # key block, then the inner digest
    return inner + outer

L = 64
cases = [("ends in a bad pad", None), ("ends in 00", 0), ("ends in 01 01", 1),
         ("ends in 02 02 02", 2)]
for name, p in cases:
    n = L - TAG if p is None else L - (p + 1) - TAG   # bad pad: treated as no padding
    print(f"{name:18} MAC over {HEADER + n} bytes: {compressions(n)} SHA-1 calls")
```

```text id="lucky13-out"
ends in a bad pad  MAC over 57 bytes: 5 SHA-1 calls
ends in 00         MAC over 56 bytes: 5 SHA-1 calls
ends in 01 01      MAC over 55 bytes: 4 SHA-1 calls
ends in 02 02 02   MAC over 54 bytes: 4 SHA-1 calls
```

</details>

Lucky Thirteen was hard to patch. The constant-time fix makes the receiver hash the maximum number of blocks in every case and hide which bytes it used, and OpenSSL's constant-time CBC decryption code that did this was intricate and later had bugs of its own. The structural fix is to verify the tag on the ciphertext before decrypting, with Encrypt-then-MAC or an AEAD.

**Mistake 2: Encrypt-and-MAC.** EUF-CMA says that tags cannot be forged; it says nothing about whether a tag hides its input. A MAC that copies the first bit of the message into its tag can still be unforgeable, and in E&M that bit is sent in the clear next to the ciphertext. Every deterministic MAC, HMAC included, also gives equal tags for equal messages, which tells an eavesdropper when a message repeats. SSH uses E&M with the MAC computed over a sequence number and the plaintext, so tags of repeated messages differ. With HMAC-SHA-256 there is no known leak, but the generic composition has no proof of CCA security, and SSH's security rests on the extra assumption that its MAC behaves like a pseudorandom function.

<Quiz id="q6" />

## Mistake 3: comparing tags with == {#timing-compare}

A receiver that verifies a tag with an ordinary equality test, such as Python's `==` on bytes or C's `memcmp`, usually stops at the first byte that differs. The time the comparison takes then tells the sender how many leading bytes of its guess were right.

> [!THEOREM] Early-exit comparison
> If the verifier compares an $n$-byte tag byte by byte and stops at the first mismatch, and the adversary can observe when the comparison ran longer, then the adversary can forge a valid tag for any message with at most $256n$ verification queries.

The attack fixes one position at a time. For byte 0 it tries all 256 values; the correct one makes the comparison run one step longer, because the check then fails at byte 1 instead of byte 0. It keeps that value and moves to byte 1, and so on. Each position costs at most 256 queries, so a 16-byte tag falls in at most $256 \times 16 = 4096$ queries, against about $2^{128}$ for blind guessing.

![A row of byte cells for a tag. The first three are shaded and labelled found; the next is outlined and labelled as the byte being guessed. Below, a bar chart of how many bytes the check compares for four guesses at that byte: three wrong guesses give equal short bars and the right guess gives a bar one step taller. A line at the bottom gives the total number of queries.](figures/early-exit.svg)

*Figure 4. Recovering a tag one byte at a time. A correct byte makes the comparison run one step longer, which the attacker can measure.*

The program below runs the attack against a simulated verifier. Instead of measuring real time, which is noisy, it counts the bytes compared; a real attacker averages many measurements to get the same signal.

```python title="early_exit.py"
import hashlib, hmac
key, msg = b"server secret", b"transfer 100 to Bob"
real = hmac.new(key, msg, hashlib.sha256).digest()[:16]     # 16-byte tag

def early_exit_check(tag):          # returns (accepted, bytes compared = "time")
    for i in range(16):
        if tag[i] != real[i]:
            return False, i + 1
    return True, 16

queries, guess = 0, bytearray(16)
for pos in range(16):               # attacker: one position at a time
    for v in range(256):
        guess[pos] = v
        queries += 1
        ok, time = early_exit_check(bytes(guess))
        if ok or time > pos + 1:    # it ran longer: byte pos is right
            break
print("forged tag accepted:", early_exit_check(bytes(guess))[0])
print("queries used:", queries, "of at most", 256 * 16)

def ct_equal(a, b):                 # OR of XORs over every byte
    acc = 0
    for x, y in zip(a, b):
        acc |= x ^ y
    return acc == 0 and len(a) == len(b)
print("ct_equal agrees with compare_digest:",
      ct_equal(bytes(guess), real) == hmac.compare_digest(bytes(guess), real))
```

```text id="early-exit-out"
forged tag accepted: True
queries used: 2328 of at most 4096
ct_equal agrees with compare_digest: True
```

The defence is a comparison whose running time does not depend on where the tags differ. The function `ct_equal` visits every byte, accumulates the OR of the XORs $t_i \oplus t'_i$, and tests the accumulator once at the end; the tags are equal exactly when it is 0. Python provides this as `hmac.compare_digest`. Early-exit tag checks have caused real breaks, including in the Xbox 360's authentication of boot code, in Google's Keyczar library and in OAuth implementations that verified signature tokens with ordinary string comparison.

<Quiz id="q7" />

## Mistakes 4 to 6: nonces, shared keys and missing context {#nonce-keys-context}

**Mistake 4: reusing a nonce in a nonce-based MAC.** A Carter-Wegman MAC is secure only if the mask $F_k(N)$ is used once. Two GCM messages under the same nonce share the mask, so the XOR of their tags is the XOR of two GHASH values, a known polynomial in the unknown $H$. Its roots reveal $H$, and with $H$ and one mask the attacker can tag any message under that nonce: a universal forgery. Poly1305 fails the same way. [The GCM chapter](/aes-gcm-and-chacha20-poly1305#gcm-nonce-reuse) works through the algebra.

**Mistake 5: one key in two protocols.** Suppose a server uses the same HMAC key to tag API requests and to tag session cookies. A cookie's tag is then a valid tag on whatever string the cookie contains, and if an attacker can make that string also parse as an API request, the server accepts it as one. The remedy is called **domain separation**: every MAC input and every key derivation carries an identifier of the protocol and of the purpose, or each purpose gets its own key derived under its own label, as the HKDF program above did with `myapp v1 enc` and `myapp v1 mac`. TLS 1.3 does this for every key it derives: each HKDF label starts with the string `tls13 `, so its keys cannot collide with keys that another protocol derives from the same secret.

**Mistake 6: leaving context unauthenticated.** A tag over the message alone lets an attacker move a valid message into a different context: replay it later, reorder it, change its declared type or downgrade the protocol version in an unauthenticated header. Everything the receiver uses to interpret a message (its type, the connection identifier, the sequence number, the version) belongs under the tag, either in the MAC input or in the AEAD's associated data. A useful rule: if the receiver checks a field, the field must be authenticated.

<Quiz id="q8" />

## Two decades of authentication failures {#timeline}

The same few mistakes recur through the history of deployed protocols.

| Year | Attack | What went wrong |
|---|---|---|
| 2001 | WEP (Borisov, Goldberg, Wagner) | a CRC-32 checksum in place of a MAC; CRC is linear, so flipped bits can be fixed up |
| 2002 | Vaudenay's padding oracle | CBC with MAC-then-encrypt; padding errors reported separately |
| 2011 | BEAST (Duong, Rizzo) | predictable CBC IVs in TLS 1.0, enabling chosen-plaintext attacks |
| 2013 | Lucky Thirteen (AlFardan, Paterson) | the timing of MAC-then-encrypt revealed padding validity |
| 2014 | POODLE (Möller, Duong, Kotowicz) | SSL 3.0 did not cover the padding bytes with the MAC |
| 2016 | DROWN (Aviram and others) | a cross-protocol Bleichenbacher attack via SSLv2 export RSA |

DROWN is a failure of key exchange: it attacked RSA decryption, and no MAC was involved. It belongs in the table because it shows the cost of mistake 5. The same RSA key served both a modern TLS server and an old SSLv2 one, and the old protocol leaked enough to break the new one. The other five rows share a single lesson: authenticate the ciphertext, verify before decrypting, and use an AEAD where one is available.

## An interface that is hard to misuse {#api}

Most of the failures above were made by programmers who used correct primitives in the wrong way. A library interface can rule out most of them, and the [interface rules from the counter-mode chapter](/counter-mode-and-malleability#aead-api) follow from the analysis in this chapter.

1. **One call for one job.** Expose $\mathrm{Enc}(k, N, A, m)$ and its matching decryption, with no separate encrypt and MAC functions for the caller to order and key.
2. **Reject before decrypting.** Decryption verifies the tag first, and releases no plaintext until the tag has passed.
3. **No partial output.** A streaming decryptor that hands out blocks before the final tag check lets the application act on data that later turns out to be forged. Long streams should be cut into chunks, each sealed as its own AEAD message.
4. **One opaque error.** Bad padding, a bad tag and a bad length all return the same $\bot$, at the same time. Distinguishable errors are what turned CBC into a padding oracle.

## A last exercise {#last-exercise}

A sensor sends readings to a server. The firmware encrypts each reading with AES-CBC, computes HMAC-SHA-256 over the plaintext with the same AES key, and appends the tag inside the encryption. The server decrypts, replies "bad padding" or "bad MAC" on failure, and compares tags with `==` after truncating them to 10 bytes. The device type is sent in a clear header that is not authenticated. List the mistakes, say what an attacker could do with each, and propose a fixed design. How many verification queries would the early-exit attack need at most against the truncated tag?

> [!SOLUTION] Show solution
> 1. **MAC-then-encrypt with CBC** (mistake 1): forged ciphertexts are decrypted and unpadded before any check, which invites padding-oracle and timing attacks.
> 2. **Two error messages**: "bad padding" against "bad MAC" is a padding oracle that recovers readings byte by byte, even without timing.
> 3. **One key for the cipher and the MAC**: the theorem's independence assumption fails. Derive two keys with HKDF under distinct labels.
> 4. **Early-exit comparison** (mistake 3): with a 10-byte tag the attack needs at most
> $$
> 256 \times 10 = 2560
> $$
> queries. Use a constant-time comparison.
> 5. **Unauthenticated device type** (mistake 6): an attacker can relabel a reading as coming from a different kind of device. Put the header in the associated data.
> 6. **The fix**: seal each reading with an AEAD such as AES-GCM, with a counter as the nonce (never repeated under one key), the header and a sequence number as associated data, and a single opaque error. The receiver then verifies before it decrypts, and every field it uses is covered by the tag.

## Sources {#sources}

- M. Bellare and C. Namprempre, "Authenticated Encryption: Relations among Notions and Analysis of the Generic Composition Paradigm", ASIACRYPT 2000; Journal of Cryptology, 2008.
- H. Krawczyk, "The Order of Encryption and Authentication for Protecting Communications (or: How Secure Is SSL?)", CRYPTO 2001.
- N. J. AlFardan and K. G. Paterson, "Lucky Thirteen: Breaking the TLS and DTLS Record Protocols", IEEE Symposium on Security and Privacy, 2013.
- S. Vaudenay, "Security Flaws Induced by CBC Padding: Applications to SSL, IPSEC, WTLS...", EUROCRYPT 2002.
- N. Borisov, I. Goldberg and D. Wagner, "Intercepting Mobile Communications: The Insecurity of 802.11", MobiCom 2001.
- B. Möller, T. Duong and K. Kotowicz, "This POODLE Bites: Exploiting the SSL 3.0 Fallback", 2014.
- N. Aviram and others, "DROWN: Breaking TLS Using SSLv2", USENIX Security 2016.
- H. Krawczyk and P. Eronen, RFC 5869, "HMAC-based Extract-and-Expand Key Derivation Function (HKDF)", May 2010.
- M. Dworkin, NIST SP 800-38D, "Recommendation for Block Cipher Modes of Operation: Galois/Counter Mode (GCM) and GMAC", November 2007.
- E. Rescorla, RFC 8446, the specification of TLS 1.3, August 2018.
- T. Ylonen and C. Lonvick, RFC 4253, "The Secure Shell (SSH) Transport Layer Protocol", January 2006.
