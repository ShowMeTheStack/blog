---
title: "Hashes, MACs and Lightweight AEAD: SHA-2, HMAC, Carter-Wegman MACs and Ascon"
slug: "hashes-macs-and-lightweight-aead"
date: "2026-12-23"
updated: "2026-12-23"
description: "How hardware gets integrity: Merkle-Damgård hashing and SHA-256, length extension and why HMAC stops it, Carter-Wegman MACs such as GHASH and Poly1305, how short a memory tag may be, and Ascon, the permutation-based AEAD that NIST standardised for small devices."
tags: [hardware-security, cryptography, sha-256, hmac, carter-wegman, poly1305, ascon, aead, tag-truncation]
series: "hardware-security"
series_order: 21
teaches: [hws-merkle-damgard-and-sha2, hws-hmac-construction, hws-carter-wegman-mac, hws-ascon-aead, hws-tag-truncation]
mentions: [hashes-macs, hmac-key-strength, universal-hashing]
prerequisites: [cipher-modes-for-memory-and-storage]
merged_from: []
---

A memory-encryption engine has to notice when someone changes a line of DRAM. A boot ROM has to decide whether a firmware image is the one the vendor released, and a sensor node with a tiny silicon budget has to encrypt and authenticate its readings. All three need integrity, and they get it from the primitives in this chapter: hash functions such as SHA-256, message authentication codes (MACs) built from a hash (HMAC) or from a universal hash (the Carter-Wegman family, which includes GHASH and Poly1305), and Ascon, the permutation-based authenticated cipher that NIST standardised for constrained devices.

For each construction the chapter shows how it is built, reproduces a published test vector in a short program, and says what it costs in hardware. The section on tag length then answers the question memory engines face most directly: how few tag bits are enough.

**Prerequisites:** [Cipher modes for memory and storage](/cipher-modes-for-memory-and-storage) for CTR and GCM, [Cryptography essentials](/crypto-essentials-for-hardware-security) for security strength, the [birthday bound](/crypto-essentials-for-hardware-security#birthday) and [why encryption needs a tag](/crypto-essentials-for-hardware-security#integrity), and the operating-systems chapter for what [hash functions](/cryptography-for-operating-systems#hashes) and [MACs](/cryptography-for-operating-systems#mac) promise.

## Building a hash from a compression function {#merkle-damgard}

A hash function maps an input of any length to a fixed-size digest, and a cryptographic one must resist preimages, second preimages and collisions. Hardware, however, is a fixed circuit with a fixed number of input wires. It cannot take a whole firmware image at once, so every practical hash is built from a smaller function that it applies over and over.

The classic construction is due to Merkle and to Damgård, who published it independently at CRYPTO 1989. A **compression function** $f$ takes an $n$-bit chaining value and a $b$-bit message block and returns a new $n$-bit chaining value. The message is padded and cut into blocks $M_1, \dots, M_\ell$, and

$$
\begin{aligned}
h_0 &= \mathrm{IV},\\
h_i &= f(h_{i-1}, M_i),\\
H(M) &= h_\ell .
\end{aligned}
$$

The initial value $\mathrm{IV}$ is a fixed public constant. The circuit is one copy of $f$ and an $n$-bit register for $h$, and it can hash a message of any length while storing only the current block.

![A row of three compression boxes f. The first takes IV from the left and block M1 from above; each passes its chaining value h1, h2 to the next, which also takes the next block. The last block holds M3 followed by the padding. The last box outputs h3, which is the digest. Below, drawn dashed, an attacker copies h3 into a fourth box f that takes the block "extra plus new padding" and outputs h4, a digest of a longer message that starts with the original.](figures/md-chain.svg)

*Figure 1. The Merkle-Damgård chain. The digest is the last chaining value, so anyone holding it can continue the chain (dashed).*

**Padding.** SHA-256 uses blocks of $b = 512$ bits. To a message of $L$ bytes it appends the byte 0x80 (a single 1 bit followed by seven 0 bits), then zero bytes, then the message length in bits as a 64-bit number, choosing the number of zeros so that the total is a multiple of 64 bytes. The padding therefore adds at least 9 bytes, and the message occupies

$$
\left\lceil \frac{L + 9}{64} \right\rceil \text{ blocks.}
$$

The three-byte message `abc` fits in one block: 3 message bytes, the byte 0x80, 52 zero bytes and 8 length bytes holding 24, since $3 + 1 + 52 + 8 = 64$. A 55-byte message also fits in one block, because $55 + 9 = 64$, but a 56-byte message needs two.

> [!THEOREM] Merkle-Damgård
> If the compression function $f$ is collision resistant, then the hash $H$ built from it, with padding that ends in the message length, is collision resistant.

The argument runs backwards from the end. Suppose $H(M) = H(M')$ for two different messages. The last calls to $f$ produce the same output. If their inputs differ, they are a collision of $f$. If their inputs are equal, the last blocks are equal and so are the encoded lengths, so both messages have the same number of blocks, and the same reasoning applies to the call before. Since $M \ne M'$, some step must have different inputs and equal outputs, which is a collision of $f$.

The length field is what makes the argument work, and appending it is called **Merkle-Damgård strengthening**. The construction has a structural weakness all the same: the digest is the complete internal state at the end of the chain. The section on [length extension](#length-extension) shows what an attacker does with it.

<Quiz id="q1" />

## Inside SHA-256 {#sha256}

SHA-256, from the NIST Secure Hash Standard (FIPS 180-4), is the hash that secure boot, TPM measurements and most of the web's public-key infrastructure use. Its compression function holds the 256-bit chaining value as eight 32-bit words $a, b, \dots, h$.

1. **Message schedule.** The 16 words of the block are expanded to 64 words $W_0, \dots, W_{63}$. Each new word mixes four earlier ones with shifts, rotations and additions.
2. **64 rounds.** Round $t$ computes two temporaries,

   $$
   \begin{aligned}
   T_1 &= h + \Sigma_1(e) + \mathrm{Ch}(e,f,g) + K_t + W_t,\\
   T_2 &= \Sigma_0(a) + \mathrm{Maj}(a,b,c),
   \end{aligned}
   $$

   then shifts the words down by one position, setting $a = T_1 + T_2$ and $e = d + T_1$. $\mathrm{Ch}$ chooses $f$ or $g$ bit by bit according to $e$, $\mathrm{Maj}$ takes the bitwise majority of $a, b, c$, and each $\Sigma$ is the XOR of three rotations of its word. All additions are modulo $2^{32}$.
3. **Feed-forward.** The eight words after round 64 are added to the eight words that entered, which makes the compression function hard to run backwards.

The constants are chosen so that no one could have hidden a weakness in them: $K_0, \dots, K_{63}$ are the first 32 bits of the fractional parts of the cube roots of the first 64 primes, and the IV comes from the square roots of the first eight primes. The program at the end of this section computes them this way and gets `428a2f98` for $K_0$, the value printed in the standard.

**What it costs in hardware.** A straightforward core computes one round per cycle, so a 512-bit block takes 64 cycles, or 8 bits per cycle. At 500 MHz that is 4 Gbit/s. The critical path is the new value of $a$, which sums seven 32-bit operands ($h$, $\Sigma_1$, $\mathrm{Ch}$, $K_t$, $W_t$, $\Sigma_0$ and $\mathrm{Maj}$). Designers compress them with carry-save adders and finish with one carry-propagate adder. Two rounds per cycle halve the cycle count but lengthen that path. The chain itself cannot be parallelised: block $i$ needs $h_{i-1}$, so one long message is hashed strictly in sequence, and only independent messages can share a pipelined core.

| Algorithm | Word | Block | Rounds | Digest | Message limit |
|---|---|---|---|---|---|
| SHA-224 | 32 bits | 512 bits | 64 | 224 bits | $2^{64}$ bits |
| SHA-256 | 32 bits | 512 bits | 64 | 256 bits | $2^{64}$ bits |
| SHA-384 | 64 bits | 1024 bits | 80 | 384 bits | $2^{128}$ bits |
| SHA-512 | 64 bits | 1024 bits | 80 | 512 bits | $2^{128}$ bits |
| SHA-512/256 | 64 bits | 1024 bits | 80 | 256 bits | $2^{128}$ bits |

SHA-224, SHA-384 and SHA-512/256 run the compression function of their larger relative with a different IV and output only part of the final state. SHA-512/256 is often faster than SHA-256 on 64-bit processors, because it processes twice as many bytes per compression with 80 rounds instead of 64. SHA-3 belongs to a different family: it is a sponge built on the Keccak permutation, the same design idea that [Ascon](#ascon) uses.

<details><summary>Full program: SHA-256 from the standard, with computed constants</summary>

```python title="sha256_ref.py"
# SHA-256 in pure Python, written from the NIST standard for teaching.
# The constants are computed, not copied: K from the cube roots of the
# first 64 primes, the initial value H0 from the square roots of the first 8.
import hashlib

M32 = (1 << 32) - 1
PRIMES = [p for p in range(2, 312) if all(p % d for d in range(2, p))][:64]


def iroot(n, k):                      # floor of the k-th root of n
    x = 1 << (n.bit_length() // k + 1)
    while True:
        y = ((k - 1) * x + n // x ** (k - 1)) // k
        if y >= x:
            return x
        x = y


K = [iroot(p << 96, 3) & M32 for p in PRIMES]        # 32 fractional bits
H0 = [iroot(p << 64, 2) & M32 for p in PRIMES[:8]]


def rotr(x, n):
    return ((x >> n) | (x << (32 - n))) & M32


def compress(state, block):          # one 64-byte block, 64 rounds
    w = [int.from_bytes(block[i:i + 4], "big") for i in range(0, 64, 4)]
    for t in range(16, 64):
        s0 = rotr(w[t - 15], 7) ^ rotr(w[t - 15], 18) ^ (w[t - 15] >> 3)
        s1 = rotr(w[t - 2], 17) ^ rotr(w[t - 2], 19) ^ (w[t - 2] >> 10)
        w.append((w[t - 16] + s0 + w[t - 7] + s1) & M32)
    a, b, c, d, e, f, g, h = state
    for t in range(64):
        S1 = rotr(e, 6) ^ rotr(e, 11) ^ rotr(e, 25)
        ch = (e & f) ^ (~e & g)
        t1 = (h + S1 + ch + K[t] + w[t]) & M32
        S0 = rotr(a, 2) ^ rotr(a, 13) ^ rotr(a, 22)
        maj = (a & b) ^ (a & c) ^ (b & c)
        a, b, c, d, e, f, g, h = (t1 + S0 + maj) & M32, a, b, c, (d + t1) & M32, e, f, g
    return [(x + y) & M32 for x, y in zip(state, (a, b, c, d, e, f, g, h))]


def md_pad(n):                       # the padding SHA-256 appends to n bytes
    zeros = (55 - n) % 64
    return b"\x80" + b"\x00" * zeros + (8 * n).to_bytes(8, "big")


def sha256_from(digest, done, tail):
    # Continue hashing from a digest: the chaining value after `done` bytes.
    state = [int.from_bytes(digest[i:i + 4], "big") for i in range(0, 32, 4)]
    data = tail + md_pad(done + len(tail))
    for i in range(0, len(data), 64):
        state = compress(state, data[i:i + 64])
    return b"".join(x.to_bytes(4, "big") for x in state)


def sha256(msg):
    return sha256_from(b"".join(x.to_bytes(4, "big") for x in H0), 0, msg)


if __name__ == "__main__":
    d = sha256(b"abc")
    print("SHA-256('abc') =", d.hex())
    print("equals hashlib :", d == hashlib.sha256(b"abc").digest())
    print("K[0], H0[0]    :", format(K[0], "08x"), format(H0[0], "08x"))
    for n in (0, 3, 55, 56, 64, 120):
        print(f"{n:3d}-byte message: {(n + len(md_pad(n))) // 64} block(s)")
    ok = all(sha256(bytes(range(n % 256)) * 3) == hashlib.sha256(bytes(range(n % 256)) * 3).digest()
             for n in range(0, 200, 7))
    print("agrees with hashlib on 29 more inputs:", ok)
```

```text id="sha256-out"
SHA-256('abc') = ba7816bf8f01cfea414140de5dae2223b00361a396177a9cb410ff61f20015ad
equals hashlib : True
K[0], H0[0]    : 428a2f98 6a09e667
  0-byte message: 1 block(s)
  3-byte message: 1 block(s)
 55-byte message: 1 block(s)
 56-byte message: 2 block(s)
 64-byte message: 2 block(s)
120-byte message: 3 block(s)
agrees with hashlib on 29 more inputs: True
```

</details>

The digest of `abc` is the example value printed in the standard, and the function `sha256_from` already contains the attack of the next section: it restarts the chain from any digest.

## Length extension {#length-extension}

The obvious way to make a MAC from a hash is to hash the key and the message together, $\mathrm{tag} = H(K \,\|\, M)$. With a Merkle-Damgård hash this is broken, because the tag is the full chaining value after the padded input $K \,\|\, M \,\|\, \mathrm{pad}$.

An attacker who knows $M$, the tag and the length of $K$, but not $K$ itself, loads the tag into the chaining register and keeps compressing. Hashing a chosen suffix $x$ from there gives

$$
H(K \,\|\, M \,\|\, \mathrm{pad} \,\|\, x),
$$

which is a valid tag for the new message $M' = M \,\|\, \mathrm{pad} \,\|\, x$. The attacker never touched the key. If the key length is unknown, a few guesses find it. In the program below a server's 16-byte key and a 21-byte request make 37 bytes, so SHA-256 appended $64 - 37 = 27$ bytes of padding: the byte 0x80, 18 zero bytes and an 8-byte length. Those 27 bytes, which the attacker can compute, become "glue" in the middle of the forged message.

```python title="length_ext.py"
# Length extension against the naive MAC SHA-256(key || msg), and against HMAC.
import hashlib
import hmac
from sha256_ref import md_pad, sha256_from

KEY = b"0123456789abcdef"                    # the server's secret, 16 bytes
msg = b"user=alice&role=guest"
tag = hashlib.sha256(KEY + msg).digest()     # naive MAC, sent with msg

# The attacker knows msg, tag and len(KEY), but not KEY itself.
glue = md_pad(len(KEY) + len(msg))           # the padding SHA-256 added
extra = b"&role=admin"
forged = msg + glue + extra
forged_tag = sha256_from(tag, len(KEY) + len(msg) + len(glue), extra)

print("glue bytes      :", len(glue))
print("forged length   :", len(forged), "bytes")
print("naive MAC valid :", hashlib.sha256(KEY + forged).digest() == forged_tag)

h = hmac.new(KEY, msg, hashlib.sha256).digest()
h_forged = sha256_from(h, len(KEY) + len(msg) + len(glue), extra)
print("HMAC forgery    :", hmac.new(KEY, forged, hashlib.sha256).digest() == h_forged)
```

```text id="length-ext-out"
glue bytes      : 27
forged length   : 59 bytes
naive MAC valid : True
HMAC forgery    : False
```

The server recomputes $H(K \,\|\, M')$ with its own key and accepts the 59-byte request. A parser that keeps the last `role` field now sees `admin`. The same steps against an HMAC tag produce a value the server rejects, for the reason given in the [next section](#hmac).

Length extension needs the digest to be the whole final state. Truncated variants hide part of it: SHA-512/256 withholds 256 of its 512 state bits and SHA-384 withholds 128, so an attacker would have to guess them. SHA-224 withholds only 32 bits, which is a weak barrier. Sponge hashes such as SHA-3 and Ascon-Hash256 never output their capacity, so they are immune. HMAC is immune by construction.

> [!DEEPER] Going deeper: putting the key at the end
>
> The secret-suffix MAC $H(M \,\|\, K)$ resists length extension, because the key is compressed last. It fails in a different way. Suppose an attacker finds offline two different messages $M_1$ and $M_2$, each a whole number of blocks and of equal length, after which the chaining values agree. Finding such an internal collision costs the same birthday effort as an ordinary collision. Every later block and the padding are then processed identically, so $H(M_1 \,\|\, K) = H(M_2 \,\|\, K)$ for every key: one tag for $M_1$ is also a tag for $M_2$. The MAC is then only as strong as the collision resistance of $H$, which for a 256-bit hash is 128 bits instead of 256, and nothing for MD5 or SHA-1, whose collisions are known. HMAC was designed to avoid both weaknesses.

<Quiz id="q2" />

## HMAC {#hmac}

HMAC was defined by Bellare, Canetti and Krawczyk at CRYPTO 1996 and standardised in RFC 2104 and in NIST FIPS 198-1. It wraps the hash twice:

$$
\begin{aligned}
\mathrm{HMAC}(K, M) = H\bigl(&(K_0 \oplus \mathrm{opad}) \,\|\, \\
&H((K_0 \oplus \mathrm{ipad}) \,\|\, M)\bigr).
\end{aligned}
$$

Here $B$ is the hash's block size in bytes, 64 for SHA-256. The key is first brought to exactly $B$ bytes: a key longer than $B$ is replaced by its hash, and the result, or a shorter key, is padded with zero bytes to $B$, giving $K_0$. The constant ipad is the byte 0x36 repeated $B$ times and opad is 0x5C repeated $B$ times, so the inner and outer keys differ in many bits.

![HMAC as two hash calls. The key K0 is XORed with ipad to form the first block of the inner hash, which then reads the message M and outputs a 256-bit inner digest. K0 XOR opad forms the first block of the outer hash, which reads the inner digest and outputs the tag. The chaining values after the two key blocks are marked as precomputable, since they depend only on the key.](figures/hmac.svg)

*Figure 2. HMAC. The inner digest never leaves the device, and the outer call reads one key block and one digest, nothing else.*

**Why length extension fails.** Extending the published tag gives a hash whose outer input is a key block, a 32-byte digest, padding and an attacker's suffix. A genuine HMAC always feeds the outer hash exactly one key block and one 32-byte digest, so the extended value is not the HMAC of any message. Extending the inner hash would work, but its output is consumed inside the device and never published.

**Why it is secure.** Bellare proved in 2006 (CRYPTO) that HMAC is a pseudorandom function as long as the compression function, keyed through its chaining input, is one. The proof does not need collision resistance, which is why HMAC-SHA-1 remained unbroken after SHA-1 collisions were found. A pseudorandom function makes a good MAC: without the key, every tag on a new message looks like a fresh random string.

The program builds HMAC from this definition and checks it against three cases of RFC 4231. Case 1 uses a 20-byte key, case 5 keeps only the first 128 bits of the tag, and case 6 uses a 131-byte key, which is longer than the block and therefore hashed first.

```python title="hmac_rfc4231.py"
# HMAC-SHA-256 built from its definition, checked against RFC 4231.
import hashlib

B = 64                                        # SHA-256 block size in bytes


def my_hmac(key, msg):
    if len(key) > B:
        key = hashlib.sha256(key).digest()    # long keys are hashed first
    key = key.ljust(B, b"\x00")               # then padded with zeros to B
    inner = hashlib.sha256(bytes(k ^ 0x36 for k in key) + msg).digest()
    return hashlib.sha256(bytes(k ^ 0x5C for k in key) + inner).digest()


cases = [  # (case, key, data, expected tag from the RFC)
    (1, b"\x0b" * 20, b"Hi There",
     "b0344c61d8db38535ca8afceaf0bf12b881dc200c9833da726e9376c2e32cff7"),
    (5, b"\x0c" * 20, b"Test With Truncation", "a3b6167473100ee06e0c796c2955552b"),
    (6, b"\xaa" * 131, b"Test Using Larger Than Block-Size Key - Hash Key First",
     "60e431591ee0b67f0d8a26aacbf5b77f8e0bc6213728c5140546040f0ee37f54"),
]
for n, key, data, want in cases:
    tag = my_hmac(key, data)[:len(want) // 2]     # case 5 keeps 128 bits
    print(f"case {n}: key {len(key):3d} bytes, tag {8 * len(tag)} bits,",
          "matches" if tag.hex() == want else "DIFFERS")
print("case 1 tag:", my_hmac(b"\x0b" * 20, b"Hi There").hex())
```

```text id="hmac-out"
case 1: key  20 bytes, tag 256 bits, matches
case 5: key  20 bytes, tag 128 bits, matches
case 6: key 131 bytes, tag 256 bits, matches
case 1 tag: b0344c61d8db38535ca8afceaf0bf12b881dc200c9833da726e9376c2e32cff7
```

**Cost in hardware.** For a message of at most 55 bytes, HMAC-SHA-256 runs four compressions: the inner key block, the message block, the outer key block, and one block holding the 32-byte inner digest with its padding, since $32 + 9 = 41$ bytes fit in 64. The two key blocks depend only on the key, so an engine can compress them once and store the two resulting chaining values, 512 bits in total, in place of the key. Each short message then costs two compressions, twice the cost of a plain hash. A hardware engine also compares tags over all bits before it answers. A comparator that stops at the first wrong byte leaks, through its timing, how many leading bytes of a guess were right, and the attacker can then find a valid tag byte by byte.

The key must carry real entropy. HMAC-SHA-256 under a short human-chosen key is only as strong as that key, which is the weakness the [JWT chapter](/spring-security-jwt) shows for HS256 tokens.

<Quiz id="q3" />

## Carter-Wegman MACs {#carter-wegman}

HMAC costs at least two runs of a 64-round compression function per message. Wegman and Carter showed in 1981 (Journal of Computer and System Sciences) that a MAC can be split into two cheaper parts: a fast keyed hash that only needs to be *universal*, and a one-time pad that hides its output. The tag is

$$
\mathrm{tag} = h_r(M) + \mathrm{pad}_k(N),
$$

where $r$ is the hash key, $N$ is a nonce used once, and the pad comes from a block cipher or other pseudorandom function under a second key $k$.

**What the hash must satisfy.** The family $h_r$ is **$\varepsilon$-almost-$\Delta$-universal** if, for any two different messages $M \ne M'$ and any difference $\Delta$, a random key gives $\Pr_r[h_r(M) - h_r(M') = \Delta] \le \varepsilon$. This is a statement about the key only, so the hash needs no cryptographic hardness at all. The same idea defends hash tables against chosen keys, where [universal hashing](/hashing#load-factor) bounds the chance that two keys share a bucket.

**The polynomial hash.** Treat the message blocks $m_1, \dots, m_\ell$ as numbers modulo a prime $p$ and evaluate a polynomial at the secret point $r$:

$$
\begin{aligned}
h_r(M) = {}&m_1 r^\ell + m_2 r^{\ell-1} + \cdots\\
&+ m_\ell\, r \pmod p .
\end{aligned}
$$

For two different messages of $\ell$ blocks, $h_r(M) - h_r(M') - \Delta$ is a nonzero polynomial in $r$ of degree at most $\ell$, and such a polynomial has at most $\ell$ roots modulo $p$. So $\varepsilon = \ell / p$.

**Problem.** Take $p = 101$ and two-block messages $M = (3, 5)$ and $M' = (4, 1)$. For how many keys $r$ do their hashes collide?

> [!SOLUTION] Show solution
>
> 1. Write the difference $D(r) = h_r(M) - h_r(M')$ as a polynomial in $r$:
>
>    $$
>    \begin{aligned}
>    D(r) &= (3-4)\,r^2 + (5-1)\,r\\
>    &= r\,(4 - r) \pmod{101}.
>    \end{aligned}
>    $$
>
> 2. It is zero exactly when $r = 0$ or $r = 4$, since 101 is prime.
> 3. Check $r = 4$: $3 \cdot 16 + 5 \cdot 4 = 68$ and $4 \cdot 16 + 1 \cdot 4 = 68$.
> 4. So 2 of the 101 keys collide, a probability of $2/101 \approx 0.0198$, which equals the bound $\ell/p$ with $\ell = 2$.

**Why the pad is needed.** The polynomial hash is linear in the message. A tag without a pad, $h_r(M)$ alone, lets an attacker who sees one message and its tag solve for $r$. With a fresh pad per message the tag is a one-time-pad encryption of the hash, and it reveals nothing about $r$. A forger must then hit $h_r(M') - h_r(M) = \Delta$ for some chosen $\Delta$ without knowing $r$, which succeeds with probability at most $\varepsilon$ per attempt. The nonce is the weak point: if a pad is ever reused, subtracting the two tags cancels it and leaves a polynomial equation in $r$, whose roots give the hash key and allow forgeries on any message. The [modes chapter](/cipher-modes-for-memory-and-storage#gcm-reuse) works this through for GCM.

![The message blocks m1, m2, m3 enter a chain of multiply-add units: each adds a block to the accumulator and multiplies by the hash key r, modulo p. Separately, a pseudorandom function under key k turns the nonce N into a pad. The accumulator and the pad are added to form the tag. A note says the pad path does not depend on the message and can be computed in advance.](figures/carter-wegman.svg)

*Figure 3. A Carter-Wegman MAC. The hash path does one multiply-add per block; the pad path runs in parallel.*

Three instances matter in hardware.

- **GHASH**, the hash inside [GCM](/cipher-modes-for-memory-and-storage#gcm), works in the field $\mathrm{GF}(2^{128})$. Its key is $H = E_K(0^{128})$, and the pad is the encryption of the pre-counter block $J_0$. Addition is XOR and multiplication is carry-less, so a multiplier is an array of ANDs and XORs with no carry chain.
- **Poly1305**, by Bernstein (FSE 2005), works modulo the prime $2^{130} - 5$, close to a power of two so that reduction is cheap. Each 16-byte block gets a 1 byte appended before it is read as a number, so that messages differing only in trailing zeros hash differently. The key $r$ is "clamped": 22 of its 128 bits are forced to zero, which lets software multiply with 32-bit or 64-bit arithmetic and delay the carries, and leaves 106 free bits. The pad comes from AES in Poly1305-AES or from ChaCha20 in RFC 8439.
- **Intel's SGX memory encryption engine**, described by Gueron (IEEE Security & Privacy 2016), tags each 64-byte line with a multilinear hash over $\mathrm{GF}(2^{64})$: the line's eight 64-bit words are multiplied by eight key words and summed, and the result is masked with an AES output computed from the line's address and version counter, then truncated to 56 bits.

```python title="poly1305.py"
# Poly1305: a polynomial in r over the prime 2^130 - 5, plus a one-time pad s.
P = (1 << 130) - 5
CLAMP = int("0ffffffc0ffffffc0ffffffc0fffffff", 16)


def poly1305(key, msg):
    r = int.from_bytes(key[:16], "little") & CLAMP     # hash key
    s = int.from_bytes(key[16:], "little")             # one-time pad
    acc = 0
    for i in range(0, len(msg), 16):
        block = msg[i:i + 16] + b"\x01"                # append a 1 byte
        acc = (acc + int.from_bytes(block, "little")) * r % P
    return ((acc + s) % (1 << 128)).to_bytes(16, "little")


key = bytes.fromhex("85d6be7857556d337f4452fe42d506a8"
                    "0103808afb0db2fd4abff6af4149f51b")
msg = b"Cryptographic Forum Research Group"
tag = poly1305(key, msg)
print("message:", len(msg), "bytes, so", -(-len(msg) // 16), "multiply-adds mod p")
print("tag    :", tag.hex())
print("RFC 8439 tag matches:", tag.hex() == "a8061dc1305136c6c22b8baf0c0127a9")
print("bits of r left free by the clamp:", bin(CLAMP).count("1"))
```

```text id="poly1305-out"
message: 34 bytes, so 3 multiply-adds mod p
tag    : a8061dc1305136c6c22b8baf0c0127a9
RFC 8439 tag matches: True
bits of r left free by the clamp: 106
```

Bernstein proved that for messages of at most $L$ bytes the Poly1305 hash satisfies the universal bound with

$$
\varepsilon = \frac{8 \lceil L/16 \rceil}{2^{106}} .
$$

For a 64-byte cache line this is $8 \cdot 4 / 2^{106} = 2^{-101}$ per forgery attempt. That is larger than the chance of guessing a 128-bit tag outright, because only 106 bits of r are free, but it is still negligible.

**Why these MACs suit hardware.** Each block costs one multiply-add in the field, against 64 rounds of SHA-256 per block for HMAC. The pad depends only on the key and the nonce, so it can be computed before the data arrives, which a memory engine can do as soon as it knows the address and version of the line it will read. Horner's rule is sequential, but with precomputed powers $r^2, r^3, r^4$ an engine can absorb four blocks per step, and a multilinear hash such as the SGX engine's has no chain at all: its eight multiplications run side by side.

<Quiz id="q4" />

<Quiz id="q5" />

## How short can a tag be? {#tag-truncation}

A memory engine stores one tag per 64-byte line, and every bit of tag is a bit of DRAM that holds no data. A 128-bit tag adds 25% to memory, so engines truncate. Truncation is the right tool only if the remaining bits still stop forgeries, and the answer depends on how the attacker can test guesses.

For a good MAC, the best a forger without the key can do is guess. A guess at a $t$-bit tag is right with probability $2^{-t}$, and after $q$ independent guesses the chance that at least one succeeds is

$$
1 - (1 - 2^{-t})^q \;\le\; q \cdot 2^{-t}.
$$

Two facts make short tags acceptable in memory. First, forging is an online attack: only the device holds the key, so every guess must be written to DRAM and read back by the engine. There is no birthday shortcut, because the attacker cannot test guesses offline. Second, the device decides what happens after a failure. Gueron describes the SGX engine's **drop-and-lock** policy: on a tag mismatch the engine drops the read, so no unauthenticated data enters the processor, and locks the memory controller, so the system halts and must be reset, with new keys. Each guess then costs a reboot. Gueron's analysis grants the attacker a generous 1000 guesses per second and concludes that a 56-bit tag would take about two million years to forge.

The table recomputes that analysis for four tag lengths, at 1000 guesses per second for ten years ($3.156 \times 10^{11}$ guesses).

| Tag bits | Per guess | Expected time to forge | Chance within ten years | Extra storage per line |
|---|---|---|---|---|
| 32 | $2.33 \times 10^{-10}$ | 49.7 days | almost 1 | 6.25% |
| 56 | $1.39 \times 10^{-17}$ | 2.28 million years | $4.38 \times 10^{-6}$ | 10.94% |
| 64 | $5.42 \times 10^{-20}$ | 584.54 million years | $1.71 \times 10^{-8}$ | 12.50% |
| 128 | $2.94 \times 10^{-39}$ | $1.08 \times 10^{28}$ years | $9.27 \times 10^{-28}$ | 25.00% |

![Two straight lines on a log scale of expected years to forge, against tag length from 16 to 128 bits. The blue line is for 1000 guesses per second, the red line for a billion guesses per second, six decades lower. Dots mark 32, 56 and 64 bits on both. A dashed horizontal line marks ten years: the blue line crosses it near 38 bits and the red line near 58 bits.](figures/tag-forgery.svg)

*Figure 4. Expected time to the first blind forgery. Each extra tag bit doubles it; locking after a failure moves the whole line up.*

The lock matters as much as the length. Without it, an attacker on the memory bus could test guesses at bus speed. At $10^9$ guesses per second a 32-bit tag falls in about 4.3 seconds, and even a 64-bit tag falls in about 585 years on average, which is uncomfortably close for a key that might never change. Network protocols face that situation, which is why RFC 2104 recommends HMAC tags of at least 80 bits and at least half the hash length.

NIST's Ascon standard, SP 800-232, writes these trade-offs down as rules. A truncated tag must have at least 32 bits, lengths below 64 bits need a careful risk analysis, and the length must stay fixed for the key's lifetime. The number of failed decryptions under one key is capped at $2^{t-32}$ for $64 \le t \le 128$, and at one for shorter tags unless the analysis allows more. A memory engine's lock-on-failure policy satisfies the cap of one.

<details><summary>Full program: the tag-length table</summary>

```python title="tags.py"
# How long does a t-bit tag hold against blind forgery attempts?
from math import expm1, log1p

YEAR = 365.25 * 24 * 3600            # seconds
RATE = 1000                          # forgery attempts per second (reboot after each)
LINE = 64 * 8                        # bits in a 64-byte cache line


def when(seconds):                   # a readable duration
    years = seconds / YEAR
    if years < 1:
        return f"{seconds / 86400:.1f} days"
    if years < 1e6:
        return f"{years:,.0f} years"
    if years < 1e9:
        return f"{years / 1e6:,.2f} million years"
    return f"{years:.2e} years"


print("bits  per attempt  expected time at 1000/s  P(forged in 10 years)  overhead per line")
for t in (32, 56, 64, 128):
    p = 2.0 ** -t
    q = RATE * 10 * YEAR             # attempts in ten years
    p10 = -expm1(q * log1p(-p))      # 1 - (1 - p)^q, computed stably
    print(f"{t:4d}  {p:11.2e}  {when(2 ** t / RATE):>23}  {p10:21.2e}  {100 * t / LINE:16.2f}%")
print("attempts in ten years:", f"{RATE * 10 * YEAR:.3e}")
```

```text id="tags-out"
bits  per attempt  expected time at 1000/s  P(forged in 10 years)  overhead per line
  32     2.33e-10                49.7 days               1.00e+00              6.25%
  56     1.39e-17       2.28 million years               4.38e-06             10.94%
  64     5.42e-20     584.54 million years               1.71e-08             12.50%
 128     2.94e-39           1.08e+28 years               9.27e-28             25.00%
attempts in ten years: 3.156e+11
```

</details>

> [!DEEPER] Going deeper: truncating a polynomial MAC
>
> For HMAC and Ascon, whose full tags behave like random strings, any $t$ bits of the tag are as good as a fresh $t$-bit MAC, so the per-guess bound $2^{-t}$ holds. GHASH is different, because its hash is linear over $\mathrm{GF}(2^{128})$. Ferguson showed in 2005, in comments to NIST on the GCM draft, that a forger can change a long message so that the change in the tag is a linear function of $H$, and can choose the change so that many tag bits stay the same. With a short tag the first forgery then needs far fewer guesses than $2^t$, and each successful forgery reveals bits of $H$, making the next one cheaper. This is why NIST SP 800-38D allows 32-bit and 64-bit GCM tags only under limits on the length of each message and on the number of times the key may be used for authenticated decryption ([the modes chapter](/cipher-modes-for-memory-and-storage#tag-length) works one case). The SGX engine avoids both problems. Its multilinear hash uses a separate key word for each data word, so any change to the data shifts the 64-bit hash by a uniformly random amount and the 56 bits it keeps stay uniform, and its lock retires the key after the first failure.

<Quiz id="q6" />

## Ascon: one permutation for AEAD and hashing {#ascon}

AES-GCM needs an AES core with its key schedule and a $\mathrm{GF}(2^{128})$ multiplier, which is a lot of area for a sensor node. Ascon was designed by Dobraunig, Eichlseder, Mendel and Schläffer and submitted to the CAESAR competition in 2014; its version 1.2 appeared in the Journal of Cryptology in 2021. CAESAR chose it in 2019 as the first choice for lightweight authenticated encryption, NIST selected it in February 2023, and NIST SP 800-232 (August 2025) standardises four members: Ascon-AEAD128, Ascon-Hash256 and two extendable-output functions.

**The sponge.** Ascon keeps a 320-bit state and one fixed, public permutation $p$. The state is split into an outer part, the **rate**, of $r$ bits and an inner part, the **capacity**, of $c$ bits. A sponge hash absorbs the input $r$ bits at a time by XORing it into the rate and applying $p$, then squeezes the output from the rate. The capacity is never written or read directly, which is where the security lives: generic attacks on a sponge cost about $2^{c/2}$ permutation calls. Ascon-Hash256 uses a 64-bit rate and a 256-bit capacity, giving 128-bit security, and because the capacity is never output, it cannot be length-extended.

Ascon is not a block cipher. The permutation has no key; it is a fixed function anyone can compute and invert. It becomes a keyed primitive only through the mode, which loads the key into the state. Ascon-AEAD128 uses the **duplex** form of the sponge, which absorbs and squeezes on every block, with a 128-bit rate, a 192-bit capacity, and a 128-bit key, nonce and tag.

![The 320-bit Ascon state drawn as a horizontal band, split into a 128-bit rate on top and a 192-bit capacity below, passing through four phases from left to right. Initialisation loads IV, K and N, applies p12, and XORs K into the last 128 bits. Associated-data processing XORs each 128-bit block A_i into the rate and applies p8, then flips the last state bit. Plaintext processing XORs P_i into the rate, takes the rate as C_i, and applies p8 between blocks. Finalisation XORs K into the capacity, applies p12, and outputs the tag as the last 128 bits XOR K.](figures/ascon-aead.svg)

*Figure 5. Ascon-AEAD128 encryption. Data only ever touches the top 128 bits; the key enters at the start and at the end.*

1. **Initialisation.** The state is set to $\mathrm{IV} \,\|\, K \,\|\, N$, which is $64 + 128 + 128 = 320$ bits. The 12-round permutation $p^{12}$ is applied, and $K$ is XORed into the last 128 bits.
2. **Associated data.** The data is padded with a 1 bit and zeros to 128-bit blocks. Each block is XORed into the rate and followed by $p^8$. Then the last bit of the state is flipped, even when there is no associated data, so that associated data and plaintext can never be confused.
3. **Plaintext.** Each 128-bit block is XORed into the rate, and the rate is output as the ciphertext block. $p^8$ runs between blocks, and the last partial block is padded like the associated data.
4. **Finalisation.** $K$ is XORed into the capacity, $p^{12}$ runs, and the tag is the last 128 bits of the state XORed with $K$.

The second key addition at each end is a hardware feature. If an attacker recovers the internal state during the data phase, through a side channel or by repeating a nonce, the keyed finalisation still stops the state from leading to the key or to forgeries on arbitrary messages. The designers state this robustness explicitly. The nonce rule is the same as for [counter mode](/cipher-modes-for-memory-and-storage#ctr-reuse): two encryptions with the same key, nonce and associated data XOR their first plaintext blocks with the same rate, so the XOR of the two first ciphertext blocks equals the XOR of the two first plaintext blocks.

**One round.** The permutation applies the round $p = p_L \circ p_S \circ p_C$ twelve or eight times to the five 64-bit words $x_0, \dots, x_4$.

- $p_C$ XORs an 8-bit round constant into $x_2$ (0xf0 in the first of twelve rounds, down to 0x4b in the last; $p^8$ uses the last eight).
- $p_S$ applies a 5-bit S-box to each of the 64 columns, a column being one bit from each word. Written over whole words, the S-box is a few XORs, ANDs and NOTs, so all 64 S-boxes run at once with no table lookup.
- $p_L$ mixes each word with two rotations of itself: $\Sigma_i(x_i) = x_i \oplus (x_i \ggg a_i) \oplus (x_i \ggg b_i)$, with rotation pairs (19, 28), (61, 39), (1, 6), (10, 17) and (7, 41) for words 0 to 4.

![The Ascon state as five rows of 64 bits, labelled x0 to x4. One highlighted column, one bit from each row, passes through a 5-bit S-box box; the example column 00001 becomes 01011. To the right, one row is shown with two rotated copies of itself, rotated by 19 and 28 positions, XORed together to give the new row. A note says rotations are wiring in hardware.](figures/ascon-round.svg)

*Figure 6. One Ascon round: the S-box works down the columns, the linear layer along the rows.*

```python id="ascon-round"
def sbox_layer(s):                     # the 5-bit S-box on all 64 columns at once
    s[0] ^= s[4]; s[4] ^= s[3]; s[2] ^= s[1]
    t = [s[j] ^ (~s[(j + 1) % 5] & s[(j + 2) % 5] & M64) for j in range(5)]
    t[1] ^= t[0]; t[0] ^= t[4]; t[3] ^= t[2]; t[2] ^= M64
    return t


def permute(s, rounds):                # Ascon-p[rounds] on five 64-bit words
    for i in range(12 - rounds, 12):
        s[2] ^= 0xF0 - 0x0F * i        # round constant: 0xf0, 0xe1, ..., 0x4b
        t = sbox_layer(s)
        s[:] = [t[j] ^ rotr(t[j], a) ^ rotr(t[j], b) for j, (a, b) in enumerate(ROT)]
    return s
```

The full program below wraps this round in the four AEAD phases and in Ascon-Hash256, checks them against the designers' published test vectors for the standardised algorithms, and then measures the S-box.

```text id="ascon-out"
AEAD test   1: AD 0 B, PT  0 B -> matches
AEAD test 136: AD 3 B, PT  4 B -> matches
AEAD test 565: AD 3 B, PT 17 B -> matches
Hash256 test 1 (empty) -> matches
S-box: 04 0b 1f 14 1a 15 09 02 1b 05 08 12 1d 03 06 1c 1e 13 07 0e 00 0d 11 18 10 0c 01 19 16 0a 0f 17
largest DDT entry 8 of 32, largest |LAT| entry 8 of 16
algebraic degree of the S-box: 2
```

The S-box row equals the table in the standard, so the word-wide formulas above are the S-box. Test 565 has a 17-byte plaintext, which exercises a full block and a one-byte partial block. The last two lines measure the S-box. The difference distribution table (DDT) counts, for each input difference and output difference, how many of the 32 inputs connect them; its largest entry is 8, so one S-box passes a chosen difference with probability at most $8/32 = 1/4$, and the linear approximation table (LAT), which measures how well a parity of input bits predicts a parity of output bits, gives a best correlation of $8/16 = 1/2$. These are modest values, since 5-bit S-boxes exist whose largest DDT entry is 2. The designers accepted them for cost: the security of the permutation comes from the many S-boxes that any trail must pass through over several rounds. The algebraic degree is 2, so each output bit is a sum of products of at most two input bits, which makes [masking](/masking-in-hardware) against power analysis cheap: a masked AND of two shared values needs only a few extra logic cells.

**What it costs.** Per round, the S-box layer needs $5 \times 64 = 320$ two-input ANDs, and the linear layer needs two two-input XORs per bit, $2 \times 320 = 640$ in all. Its rotations cost nothing: in silicon they are only a different routing of the wires. Decryption runs the same permutation forwards, so no inverse circuit is needed, unlike AES in CBC or XTS decryption. Gross, Wenger, Dobraunig and Ehrenhöfer reported the first hardware results (DSD 2015) for Ascon-128, the version-1.2 predecessor of Ascon-AEAD128 with a 64-bit rate and the same permutation:

| Design | Area (kGE) | Throughput |
|---|---|---|
| One round per cycle | 7.08 | 5524 Mbit/s |
| 64-bit datapath | 4.99 | 72 Mbit/s |
| Bit-serial, lowest area | 2.57 | 14 Mbit/s |
| Threshold implementation (masked) | 7.97 | |

The areas exclude the interface logic and are given in kGE, thousands of NAND equivalents: one GE is the area of a two-input NAND in the same process. The spread of a factor of about 2.8 in area and about 400 in throughput, all from one algorithm, lets a designer fit Ascon to almost any silicon budget.

<details><summary>Full program: Ascon-AEAD128 and Ascon-Hash256</summary>

```python title="ascon.py"
# Ascon-AEAD128 and Ascon-Hash256 as NIST SP 800-232 specifies them, in pure Python,
# checked against the designers' known-answer tests.
M64 = (1 << 64) - 1
ROT = [(19, 28), (61, 39), (1, 6), (10, 17), (7, 41)]   # linear layer, word i


def rotr(x, n):
    return ((x >> n) | (x << (64 - n))) & M64


def sbox_layer(s):                     # the 5-bit S-box on all 64 columns at once
    s[0] ^= s[4]; s[4] ^= s[3]; s[2] ^= s[1]
    t = [s[j] ^ (~s[(j + 1) % 5] & s[(j + 2) % 5] & M64) for j in range(5)]
    t[1] ^= t[0]; t[0] ^= t[4]; t[3] ^= t[2]; t[2] ^= M64
    return t


def permute(s, rounds):                # Ascon-p[rounds] on five 64-bit words
    for i in range(12 - rounds, 12):
        s[2] ^= 0xF0 - 0x0F * i        # round constant: 0xf0, 0xe1, ..., 0x4b
        t = sbox_layer(s)
        s[:] = [t[j] ^ rotr(t[j], a) ^ rotr(t[j], b) for j, (a, b) in enumerate(ROT)]
    return s


def words(b):                          # bytes -> little-endian 64-bit words
    return [int.from_bytes(b[i:i + 8], "little") for i in range(0, len(b), 8)]


def to_bytes(ws, n):
    return b"".join(w.to_bytes(8, "little") for w in ws)[:n]


def pad(b, rate):                      # append the byte 0x01, then zeros
    return b + b"\x01" + b"\x00" * (rate - 1 - len(b) % rate)


def aead_encrypt(key, nonce, ad, pt):  # returns (ciphertext, 128-bit tag)
    k = words(key)
    s = permute([0x00001000808C0001] + k + words(nonce), 12)   # IV || K || N
    s[3] ^= k[0]; s[4] ^= k[1]                     # key into the capacity
    if ad:
        a = pad(ad, 16)
        for i in range(0, len(a), 16):
            w = words(a[i:i + 16]); s[0] ^= w[0]; s[1] ^= w[1]
            permute(s, 8)
    s[4] ^= 1 << 63                                # domain separation bit
    ct, p = b"", pad(pt, 16)
    for i in range(0, len(p), 16):
        w = words(p[i:i + 16]); s[0] ^= w[0]; s[1] ^= w[1]
        ct += to_bytes(s[:2], 16)                  # ciphertext = rate part
        if i + 16 < len(p):
            permute(s, 8)
    s[2] ^= k[0]; s[3] ^= k[1]                     # key before finalisation
    permute(s, 12)
    return ct[:len(pt)], to_bytes([s[3] ^ k[0], s[4] ^ k[1]], 16)


def hash256(msg):                      # rate 64 bits, 12 rounds everywhere
    s = permute([0x0000080100CC0002, 0, 0, 0, 0], 12)
    p = pad(msg, 8)
    for i in range(0, len(p), 8):
        s[0] ^= words(p[i:i + 8])[0]
        permute(s, 12)
    out = to_bytes([s[0]], 8)
    while len(out) < 32:
        permute(s, 12)
        out += to_bytes([s[0]], 8)
    return out


def sbox(x):                           # one column; x0 (word 0) is the top bit
    t = sbox_layer([(x >> (4 - j)) & 1 for j in range(5)])
    return sum((t[j] & 1) << (4 - j) for j in range(5))


if __name__ == "__main__":
    key, nonce = bytes(range(16)), bytes(range(16, 32))
    kats = [(1, b"", b"", "4F9C278211BEC9316BF68F46EE8B2EC6"),
            (136, b"012", bytes(range(32, 36)), "66D0D52B81A1BE64DB64E4D3E2C5E690FF507673"),
            (565, b"012", bytes(range(32, 49)),
             "66D0D52BF401C6DC1C0AD4DACD1D94C4F34845E7276E49BF721C3FC7A2F85F0945")]
    for n, ad, pt, want in kats:
        ct, tag = aead_encrypt(key, nonce, ad, pt)
        ok = (ct + tag).hex().upper() == want
        print(f"AEAD test {n:3d}: AD {len(ad)} B, PT {len(pt):2d} B ->", "matches" if ok else "DIFFERS")
    ok = hash256(b"").hex().upper() == ("0B3BE5850F2F6B98CAF29F8FDEA89B64"
                                         "A1FA70AA249B8F839BD53BAA304D92B2")
    print("Hash256 test 1 (empty) ->", "matches" if ok else "DIFFERS")
    S = [sbox(x) for x in range(32)]
    print("S-box:", " ".join(f"{v:02x}" for v in S))
    ddt = max(sum(S[x] ^ S[x ^ a] == b for x in range(32))
              for a in range(1, 32) for b in range(32))
    lat = max(abs(sum(bin(a & x).count("1") % 2 == bin(b & S[x]).count("1") % 2
                      for x in range(32)) - 16) for a in range(32) for b in range(1, 32))
    print(f"largest DDT entry {ddt} of 32, largest |LAT| entry {lat} of 16")
    deg = 0
    for j in range(5):                 # algebraic normal form of output bit j
        f = [(S[x] >> j) & 1 for x in range(32)]
        for i in range(5):
            f = [f[x] ^ (f[x ^ (1 << i)] if x >> i & 1 else 0) for x in range(32)]
        deg = max([deg] + [bin(m).count("1") for m in range(32) if f[m]])
    print("algebraic degree of the S-box:", deg)
```

</details>

> [!DEEPER] Going deeper: what changed between Ascon v1.2 and the NIST standard
>
> SP 800-232 is not byte-compatible with the CAESAR-era Ascon. Ascon-AEAD128 is based on the former Ascon-128a, with the 128-bit rate and 8-round data permutation, while the former primary variant Ascon-128 used a 64-bit rate and 6 rounds. Ascon-Hash256 is based on the former Ascon-Hash. The initial values have a new format, the byte order changed from big-endian to little-endian to suit small microcontrollers, and the standard adds two options: tag truncation, with the rules given in the previous section, and nonce masking, which XORs the nonce with a second 128-bit key for better security when many keys are in use. Test vectors from before 2025 therefore do not match the standard, and an implementation must be checked against the new ones.

<Quiz id="q7" />

<Quiz id="q8" />

## A last exercise: sizing a memory tag {#last-exercise}

A memory engine must keep the chance of a successful forgery over a ten-year life below $10^{-6}$. Assume the attacker can make 1000 guesses per second, each followed by a reboot. What is the shortest tag, and what does it cost per 64-byte line? What happens if the engine does not lock after a failure and the attacker can guess at $10^9$ per second?

> [!SOLUTION] Show solution
>
> 1. Ten years at 1000 guesses per second is $q = 3.156 \times 10^{11}$ guesses.
> 2. The union bound needs $q \cdot 2^{-t} \le 10^{-6}$, so
>
>    $$
>    \begin{aligned}
>    2^t &\ge 3.156 \times 10^{17},\\
>    t &\ge \log_2(3.156 \times 10^{17}) \approx 58.13 .
>    \end{aligned}
>    $$
>
> 3. The shortest tag is 59 bits, which adds $59/512 \approx 11.5\%$ to each line.
> 4. Without the lock, $q = 3.156 \times 10^{17}$ and the bound gives $t \ge \log_2(3.156 \times 10^{23}) \approx 78.06$, so 79 bits, about 15.4% per line. Locking after a failure therefore saves 20 tag bits on every line.

The next chapter, [crypto in the ISA and in accelerators](/crypto-instructions-and-accelerators), shows the instructions that run these primitives fast in software: RISC-V's [SHA-256 instructions](/crypto-instructions-and-accelerators#helpers), carry-less multiplication for GHASH, and the [vector extensions](/crypto-instructions-and-accelerators#vector) that apply them across many blocks at once.

## Sources {#sources}

- NIST FIPS 180-4, "Secure Hash Standard (SHS)", 2015.
- NIST FIPS 198-1, "The Keyed-Hash Message Authentication Code (HMAC)", 2008.
- Krawczyk, Bellare and Canetti, RFC 2104, "HMAC: Keyed-Hashing for Message Authentication", 1997.
- Nystrom, RFC 4231, "Identifiers and Test Vectors for HMAC-SHA-224, HMAC-SHA-256, HMAC-SHA-384, and HMAC-SHA-512", 2005.
- Merkle, "One Way Hash Functions and DES", CRYPTO 1989.
- Damgård, "A Design Principle for Hash Functions", CRYPTO 1989.
- Bellare, Canetti and Krawczyk, "Keying Hash Functions for Message Authentication", CRYPTO 1996.
- Bellare, "New Proofs for NMAC and HMAC: Security without Collision-Resistance", CRYPTO 2006.
- Wegman and Carter, "New Hash Functions and Their Use in Authentication and Set Equality", *Journal of Computer and System Sciences*, 1981.
- Bernstein, "The Poly1305-AES Message-Authentication Code", FSE 2005.
- Nir and Langley, RFC 8439, "ChaCha20 and Poly1305 for IETF Protocols", 2018.
- Gueron, "Memory Encryption for General-Purpose Processors", *IEEE Security & Privacy*, 2016, and "A Memory Encryption Engine Suitable for General Purpose Processors", IACR ePrint, 2016.
- Ferguson, "Authentication Weaknesses in GCM", comments to NIST, 2005.
- NIST SP 800-38D, "Recommendation for Block Cipher Modes of Operation: Galois/Counter Mode (GCM) and GMAC", 2007.
- Dobraunig, Eichlseder, Mendel and Schläffer, "Ascon v1.2: Lightweight Authenticated Encryption and Hashing", *Journal of Cryptology*, 2021.
- NIST SP 800-232, "Ascon-Based Lightweight Cryptography Standards for Constrained Devices", 2025.
- Gross, Wenger, Dobraunig and Ehrenhöfer, "Suit up! Made-to-Measure Hardware Implementations of Ascon", DSD 2015.
