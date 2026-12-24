---
title: "EdDSA, Ed25519 and Choosing a Signature Scheme"
slug: "eddsa-and-ed25519"
date: "2026-12-24"
updated: "2026-12-24"
description: "Ed25519 built from its definition: clamped keys, deterministic nonces, fault attacks and the check that stops them, collision resilience, the RFC 8032 variants, cofactor rules and batch verification. Then RSA, ECDSA, EdDSA and the post-quantum schemes compared by speed, size and deployment, with a way to choose."
tags: [cryptography, digital-signatures, eddsa, ed25519, ed448, batch-verification, bls, post-quantum, ml-dsa, slh-dsa]
series: "cryptography"
series_order: 39
teaches: [crypto-eddsa-design-goals, crypto-ed25519, crypto-scalar-clamping, crypto-deterministic-nonces, crypto-signature-fault-attacks, crypto-collision-resilience, crypto-ed25519-variants, crypto-cofactor-verification-rules, crypto-batch-verification, crypto-bls-signatures, crypto-ed448, crypto-signature-performance, crypto-signature-sizes, crypto-post-quantum-signatures, crypto-hybrid-signatures, crypto-choosing-a-signature-scheme, crypto-advanced-signature-constructions]
mentions: [schnorr-signatures, ecdsa, rfc-6979, curve25519, x25519, montgomery-ladder, twisted-edwards-curves, sha-512, shake256, multi-scalar-multiplication, shor-algorithm, ml-dsa, slh-dsa, fn-dsa, rsa-pss, tls-1-3, fault-injection]
prerequisites: [schnorr-dsa-and-ecdsa]
merged_from: []
---

The [previous chapter](/schnorr-dsa-and-ecdsa) ended with a warning about ECDSA: every signature needs a fresh, secret and uniformly random nonce, and a single repeated or slightly biased nonce hands over the private key. EdDSA is the reply of Daniel Bernstein, Niels Duif, Tanja Lange, Peter Schwabe and Bo-Yin Yang, published in 2011. It is a Schnorr signature on a twisted Edwards curve, redesigned so that the common implementation mistakes become hard to make. Its main instance, Ed25519, is the default key type of OpenSSH and signs messages in Tor, Signal and many software-release tools.

The first part of this chapter builds Ed25519 from its definition in RFC 8032 and checks a short Python model against the test vectors printed there. The second part compares the signature schemes of this series by speed, size, deployment and resistance to quantum computers. Every program here is a toy for learning; real systems use a vetted library with constant-time code.

## What EdDSA was designed to avoid {#goals}

Each design goal of EdDSA answers a failure that had already happened with DSA or ECDSA.

1. **Deterministic signatures.** The nonce is a hash of a secret and the message, so a weak random number generator at signing time cannot leak the key.
2. **Complete addition formulas.** One formula adds any two points of a twisted Edwards curve, including a point to itself and the neutral element. The code has no special cases to forget and no branches whose timing depends on secret data.
3. **Collision resilience.** The scheme stays secure even if someone finds collisions in its hash function.
4. **Fast batch verification.** Many signatures can be checked together for much less than the cost of checking them one at a time.
5. **Small and fast.** Public keys take 32 bytes and signatures 64 bytes, and both signing and verification are among the fastest of any scheme at the 128-bit security level.

## Ed25519: the curve, the keys and two equations {#ed25519}

Ed25519 works on the twisted Edwards curve

$$-x^2 + y^2 = 1 + d\,x^2y^2$$

over the integers modulo the prime $p = 2^{255} - 19$, with $d = -121665/121666 \bmod p$. It is birationally equivalent to Curve25519 from the [chapter on standard curves](/standard-curves-and-key-sizes): a change of coordinates given by rational functions carries one curve onto the other, so both have the same group and the same security. The neutral element is the point $(0, 1)$. The curve has $8\ell$ points, where $\ell$ is a prime slightly larger than $2^{252}$; the 8 is called the **cofactor**. The base point $B$ is the point with $y = 4/5$ and even $x$, and it generates the subgroup of prime order $\ell$. The hash function $H$ is SHA-512, whose 64-byte output is read as a little-endian integer.

> [!DEFINITION] Ed25519 (RFC 8032)
> **Key generation.** Pick a random 32-byte seed. Hash it, $h = H(\text{seed})$. The first 32 bytes of $h$, clamped as the next section describes, give the secret scalar $a$. The last 32 bytes are the **nonce prefix**. The public key is $A = [a]B$, encoded in 32 bytes.
>
> **Signing** a message $m$:
>
> $$
> \begin{aligned}
> r &= H(\text{prefix} \,\Vert\, m) \bmod \ell,\\
> R &= [r]B,\\
> c &= H(R \,\Vert\, A \,\Vert\, m) \bmod \ell,\\
> s &= (r + c\,a) \bmod \ell.
> \end{aligned}
> $$
>
> The signature is the 32-byte encoding of $R$ followed by $s$ in 32 bytes: 64 bytes in all.
>
> **Verification.** Decode $A$ and $R$ and reject the signature if either is not a point of the curve or if $s \ge \ell$. Compute $c$ as above and accept exactly when
>
> $$[s]B = R + [c]A.$$

An honest signature passes because $B$ has order $\ell$, so reducing $s$ modulo $\ell$ changes nothing:

$$[s]B = [r + ca]B = [r]B + [c]([a]B) = R + [c]A.$$

This is the Schnorr verification equation from the previous chapter, with one addition: the hash takes the public key $A$ as well as $R$ and $m$. Hashing the key binds every signature to one public key.

A point is stored in 32 bytes as follows. Since $p < 2^{255}$, the $y$-coordinate fits in 255 bits, and the free top bit holds the lowest bit of $x$. A verifier recovers $x$ from the curve equation, which gives $x^2$, then takes the square root whose lowest bit matches.

![A data-flow diagram. A 32-byte seed goes into SHA-512, which outputs 64 bytes split into two halves. The first 32 bytes are clamped into the secret scalar a, which gives the public key A = [a]B. The last 32 bytes, the nonce prefix, go together with the message m into SHA-512 to give r, and then R = [r]B. R, A and m go into SHA-512 to give the challenge c. The values r, c and a combine into s = r + ca mod l. The output signature is R followed by s, 32 bytes each, 64 bytes in all.](figures/sign-flow.svg)

*Figure 1. Ed25519 signing. One hash of the seed gives two independent secrets: the scalar $a$ and the prefix that makes the nonce.*

The program below uses the first test key of RFC 8032, signs two messages and tries a few forgeries. The model it imports is in the box after it.

```python title="ed_demo.py"
# Keys, signatures and checks with the toy Ed25519 (for learning only).
from ed25519_toy import keygen, sign, verify

seed = bytes.fromhex("9d61b19deffd5a60ba844af492ec2cc4"
                     "4449c5697b326919703bac031cae7f60")    # RFC 8032 test 1
a, prefix, A = keygen(seed)
print("a mod 8 =", a % 8, "| a has", a.bit_length(), "bits")
print("public key A:", A.hex()[:16] + "...", len(A), "bytes")

m1, m2 = b"pay Bob 10", b"pay Bob 99"
sig1, sig1_again, sig2 = sign(seed, m1), sign(seed, m1), sign(seed, m2)
print("signature:", len(sig1), "bytes = R", len(sig1[:32]), "+ s", len(sig1[32:]))
print("same message, same signature:", sig1 == sig1_again)
print("other message, other R:", sig1[:32] != sig2[:32])

print("verify (m1, sig1):", verify(A, m1, sig1))
print("verify (m2, sig1):", verify(A, m2, sig1))
bad = bytearray(sig1)
bad[40] ^= 1                                  # flip one bit of s
print("verify with one bit of s flipped:", verify(A, m1, bytes(bad)))
```

```text output-of="ed_demo"
a mod 8 = 0 | a has 255 bits
public key A: d75a980182b10ab7... 32 bytes
signature: 64 bytes = R 32 + s 32
same message, same signature: True
other message, other R: True
verify (m1, sig1): True
verify (m2, sig1): False
verify with one bit of s flipped: False
```

The public key matches the one RFC 8032 prints for this seed. Signing the same message twice gives the same 64 bytes, and a different message gives a different $R$. The first line, a multiple of 8 with exactly 255 bits, is the work of clamping.

<details><summary>Full program: the Ed25519 model, checked against RFC 8032</summary>

```python title="ed25519_toy.py"
# Ed25519 as RFC 8032 defines it, in plain Python, for learning only.
# Real systems use a vetted library: this code is slow and not constant-time.
import hashlib

p = 2**255 - 19                                   # the field prime
d = -121665 * pow(121666, -1, p) % p              # the curve constant
L = 2**252 + 27742317777372353535851937790883648493   # order of B
SQRT_M1 = pow(2, (p - 1) // 4, p)                 # a square root of -1 mod p


def H_int(*parts):                                # SHA-512 read as a little-endian integer
    return int.from_bytes(hashlib.sha512(b"".join(parts)).digest(), "little")


# A point is (X, Y, Z, T) with x = X/Z, y = Y/Z and x*y = T/Z (extended coordinates).
def add(P, Q):                                    # one formula for every pair, doubling included
    X1, Y1, Z1, T1 = P
    X2, Y2, Z2, T2 = Q
    A = (Y1 - X1) * (Y2 - X2) % p
    Bv = (Y1 + X1) * (Y2 + X2) % p
    C = 2 * T1 * T2 * d % p
    D = 2 * Z1 * Z2 % p
    E, F, G, K = Bv - A, D - C, D + C, Bv + A
    return (E * F % p, G * K % p, F * G % p, E * K % p)


O = (0, 1, 1, 0)                                  # the neutral element, the point (0, 1)


def scalarmult(k, P):                             # double-and-add, low bit first
    Q = O
    while k > 0:
        if k & 1:
            Q = add(Q, P)
        P = add(P, P)
        k >>= 1
    return Q


def equal(P, Q):
    return (P[0] * Q[2] - Q[0] * P[2]) % p == 0 and (P[1] * Q[2] - Q[1] * P[2]) % p == 0


def recover_x(y, sign):                           # x from y and the sign bit, or None
    if y >= p:
        return None
    x2 = (y * y - 1) * pow(d * y * y + 1, -1, p) % p
    if x2 == 0:
        return None if sign else 0
    x = pow(x2, (p + 3) // 8, p)
    if (x * x - x2) % p:
        x = x * SQRT_M1 % p
    if (x * x - x2) % p:
        return None
    return p - x if (x & 1) != sign else x


def encode(P):                                    # 32 bytes: y, with the low bit of x on top
    zi = pow(P[2], -1, p)
    x, y = P[0] * zi % p, P[1] * zi % p
    return (y | (x & 1) << 255).to_bytes(32, "little")


def decode(b):
    y = int.from_bytes(b, "little")
    sign, y = y >> 255, y & ((1 << 255) - 1)
    x = recover_x(y, sign)
    return None if x is None else (x, y, 1, x * y % p)


By = 4 * pow(5, -1, p) % p
B = (recover_x(By, 0), By, 1, recover_x(By, 0) * By % p)    # the base point


def clamp(h32):                                   # clear bits 0, 1, 2 and 255, set bit 254
    a = int.from_bytes(h32, "little")
    return (a & ((1 << 254) - 8)) | (1 << 254)


def keygen(seed):                                 # 32-byte seed -> scalar a, nonce prefix, public key A
    h = hashlib.sha512(seed).digest()
    a = clamp(h[:32])
    return a, h[32:], encode(scalarmult(a, B))


def sign(seed, m):
    a, prefix, A = keygen(seed)
    r = H_int(prefix, m) % L                      # the nonce: a hash, no randomness
    R = encode(scalarmult(r, B))
    c = H_int(R, A, m) % L                        # the challenge
    s = (r + c * a) % L
    return R + s.to_bytes(32, "little")


def verify(A_bytes, m, sig):                      # the cofactorless check [s]B = R + [c]A
    if len(sig) != 64:
        return False
    A, R = decode(A_bytes), decode(sig[:32])
    s = int.from_bytes(sig[32:], "little")
    if A is None or R is None or s >= L:
        return False
    c = H_int(sig[:32], A_bytes, m) % L
    return equal(scalarmult(s, B), add(R, scalarmult(c, A)))


# RFC 8032, section 7.1, tests 1 to 3: secret key, public key, message, signature.
RFC8032 = [
    ("9d61b19deffd5a60ba844af492ec2cc44449c5697b326919703bac031cae7f60",
     "d75a980182b10ab7d54bfed3c964073a0ee172f3daa62325af021a68f707511a", "",
     "e5564300c360ac729086e2cc806e828a84877f1eb8e5d974d873e065224901555"
     "fb8821590a33bacc61e39701cf9b46bd25bf5f0595bbe24655141438e7a100b"),
    ("4ccd089b28ff96da9db6c346ec114e0f5b8a319f35aba624da8cf6ed4fb8a6fb",
     "3d4017c3e843895a92b70aa74d1b7ebc9c982ccf2ec4968cc0cd55f12af4660c", "72",
     "92a009a9f0d4cab8720e820b5f642540a2b27b5416503f8fb3762223ebdb69da0"
     "85ac1e43e15996e458f3613d0f11d8c387b2eaeb4302aeeb00d291612bb0c00"),
    ("c5aa8df43f9f837bedb7442f31dcb7b166d38535076f094b85ce3a2e0b4458f7",
     "fc51cd8e6218a1a38da47ed00230f0580816ed13ba3303ac5deb911548908025", "af82",
     "6291d657deec24024827e69c3abe01a30ce548a284743a445e3680d7db5ac3ac1"
     "8ff9b538d16f290ae67f760984dc6594a7c15e9716ed28dc027beceea1ec40a"),
]

if __name__ == "__main__":
    print("L is", L.bit_length(), "bits; [L]B is the neutral point:", equal(scalarmult(L, B), O))
    for i, (sk, pk, msg, sig) in enumerate(RFC8032, 1):
        seed, m = bytes.fromhex(sk), bytes.fromhex(msg)
        ok = keygen(seed)[2].hex() == pk and sign(seed, m).hex() == sig
        print(f"RFC 8032 test {i}: key and signature match {ok}, verifies {verify(bytes.fromhex(pk), m, bytes.fromhex(sig))}")
```

```text output-of="ed25519_toy"
L is 253 bits; [L]B is the neutral point: True
RFC 8032 test 1: key and signature match True, verifies True
RFC 8032 test 2: key and signature match True, verifies True
RFC 8032 test 3: key and signature match True, verifies True
```

</details>

The function `add` is the complete formula of the design goals. Doubling calls the same function with the same point twice, and no input needs a separate branch.

<Quiz id="q1" />

## Clamping the secret scalar {#clamping}

Key generation first **clamps** the 32 bytes that become $a$. Read as a little-endian integer, the 256 bits are changed in three places:

- bits 0, 1 and 2 (the lowest three) are cleared,
- bit 255 (the highest) is cleared,
- bit 254 is set.

In bytes, this means the first byte is ANDed with 248 and the last byte is ANDed with 127 and then ORed with 64. A first byte 0xA7 becomes 0xA0, and a last byte 0x15 becomes 0x55, so every clamped scalar has the form $a = 2^{254} + 8k$ with $0 \le k < 2^{251}$.

![The 256 bits of the clamped scalar drawn as a row of boxes, bit 255 on the left and bit 0 on the right. Bit 255 is forced to 0, bit 254 is forced to 1, bits 253 down to 3 are 251 free bits from the hash, and bits 2, 1 and 0 are forced to 0. Below the row, two notes: the low three zeros make a a multiple of 8, the cofactor; the fixed top bit makes every scalar exactly 255 bits long.](figures/clamp.svg)

*Figure 2. The clamped scalar. Four bits are fixed and 251 come from the hash.*

**The low three bits make $a$ a multiple of the cofactor.** The curve has $8\ell$ points. Besides the large subgroup generated by $B$ there are eight points of small order, whose order divides 8. A point that arrives from an untrusted source may be $P = P' + T$, with $P'$ in the large subgroup and $T$ a small-order point. Because $[8]T$ is the neutral element and 8 divides $a$,

$$[a]P = [a]P' + [a]T = [a]P'.$$

The small component disappears, so an attacker who feeds in such points learns nothing about $a \bmod 8$. This matters most in X25519 key exchange, the subject of the [next chapter](/diffie-hellman-and-ecdh), which clamps the same way. In Ed25519 signing the scalar only multiplies $B$, so the clamping costs nothing there.

**The fixed top bit fixes the length.** With bit 254 set and bit 255 cleared, every scalar has exactly 255 bits. A [Montgomery ladder](/ecdlp-and-scalar-multiplication) then runs the same number of steps for every key, and the running time no longer reveals how many leading zero bits a key happens to have.

Clamping leaves $2^{251}$ possible scalars. The best known attack on the discrete logarithm still needs about $\sqrt{\ell} \approx 2^{126}$ steps, so the security level is unchanged. Clamping is part of the definition and cannot be skipped: code that leaves it out computes a different public key from the same seed and fails every test vector.

<Quiz id="q2" />

## Deterministic nonces and fault attacks {#determinism}

In Ed25519 the nonce is $r = H(\text{prefix} \Vert m) \bmod \ell$. The prefix is a secret independent of $a$, so to anyone else $r$ looks like a fresh random number for every message, which nobody can predict or bias. The same message always gives the same $r$, the same $c$ and therefore the same signature, which reveals nothing new. The nonce-reuse attack of the previous chapter needs the same $r$ with two different challenges, and for two different messages the nonces differ unless SHA-512 collides.

ECDSA can get deterministic nonces too, through RFC 6979, which derives $k$ from the key and the message hash with HMAC, but only as an optional retrofit. In EdDSA the derivation is part of the definition, and the test vectors pin the exact signature bytes.

Determinism has one new weakness. Suppose an attacker can disturb the signing device, for instance with a voltage glitch, while it signs a message it has signed before. The nonce $r$ is the same in both runs. If the glitch corrupts the challenge, so that the second run uses $c' \ne c$, the attacker holds

$$s = r + c\,a, \qquad s' = r + c'a \pmod \ell .$$

Subtracting removes $r$, and

$$a \equiv (s - s')\,(c - c')^{-1} \pmod \ell .$$

The attacker can compute $c$ from the public $R$, $A$ and $m$. A fault that flips one bit of $c$ leaves only a few hundred candidates for $c'$, and each candidate is tested by comparing $[a]B$ with $A$. The value $a \bmod \ell$ is all a forger needs, because signing only uses $a$ modulo $\ell$.

> [!EXAMPLE] A fault with friendly numbers
> Take a toy group of prime order $\ell = 101$, a secret $a = 37$ and a nonce $r = 23$. The correct challenge is $c = 17$, so $s = 23 + 17 \cdot 37 = 652 \equiv 46$. The glitched run uses $c' = 50$ and gives $s' = 23 + 50 \cdot 37 = 1873 \equiv 55$. Then $s - s' \equiv -9$ and $c - c' \equiv -33$. Since $33 \cdot 49 = 1617 = 16 \cdot 101 + 1$, the inverse of 33 is 49, and $a \equiv 9 \cdot 49 = 441 \equiv 37$.

The program below does the same with the real curve. It flips bit 7 of the challenge during one signing and recovers the key.

```python title="fault.py"
# A glitch during deterministic signing leaks the key (toy, for learning only).
from ed25519_toy import B, L, H_int, encode, keygen, scalarmult, sign, verify

seed, m = bytes(range(32)), b"firmware v2"
a, prefix, A = keygen(seed)

def glitched_sign(m, bit):                    # same nonce r, one bit of c flipped
    r = H_int(prefix, m) % L
    R = encode(scalarmult(r, B))
    c = (H_int(R, A, m) % L) ^ (1 << bit)
    return R + ((r + c * a) % L).to_bytes(32, "little"), c

good = sign(seed, m)
bad, c_bad = glitched_sign(m, 7)
c_good = H_int(good[:32], A, m) % L
s_good, s_bad = (int.from_bytes(x[32:], "little") for x in (good, bad))
print("same R in both outputs:", good[:32] == bad[:32])

a_found = (s_good - s_bad) * pow(c_good - c_bad, -1, L) % L
print("recovered scalar gives A:", encode(scalarmult(a_found, B)) == A)
print("the glitched signature verifies:", verify(A, m, bad))
```

```text output-of="fault"
same R in both outputs: True
recovered scalar gives A: True
the glitched signature verifies: False
```

The last line points to the standard defence: **verify the signature before releasing it**. A glitched signature fails the check, so the device discards it and the attacker never sees $s'$. The price is one verification per signature. A second defence is **hedged signing**, which mixes fresh random bytes into the nonce, $r = H(\text{prefix} \Vert \text{random} \Vert m)$. Two runs on the same message then use different nonces, and if the random generator fails, the scheme falls back to the deterministic one and is no weaker. Hedged Ed25519 is an optional variant outside RFC 8032. The hardware side of glitching, and how chips detect it, is the subject of the hardware-security chapter on [fault attacks on RSA and ECC](/fault-attacks-on-rsa-and-ecc).

<Quiz id="q3" />

## Ed25519 next to ECDSA {#vs-ecdsa}

On curves of the same size the two schemes give the same security, and both produce 64-byte signatures. They differ in nearly everything else.

| Property | ECDSA | Ed25519 |
|---|---|---|
| Nonce | random, or derived by RFC 6979 | always derived from key and message |
| Addition formulas | incomplete, with special cases | complete |
| If the hash has collisions | signatures transfer | stays secure |
| Batch verification | no natural method | efficient |
| Signing cost | about one scalar multiplication | about one, on a faster curve |
| Verification cost | about two scalar multiplications | about one and a half |
| Signature | 64 bytes | 64 bytes |
| Public key | 33 bytes (compressed) | 32 bytes |

ECDSA verification needs two separate scalar multiplications. Ed25519 computes $[s]B - [c]A$ in a single pass over the bits, and because $B$ is fixed, the multiples of $B$ can be precomputed in a table, which makes that part cheap. A compressed ECDSA point needs one extra byte for the sign of $y$, while Ed25519 stores the sign bit of $x$ in the unused top bit of its 32 bytes.

**Collision resilience.** ECDSA signs the digest $H(m)$, and verification sees only that digest. If an attacker finds two messages with $H(m_1) = H(m_2)$ and persuades the victim to sign $m_1$, the same signature is valid for $m_2$. Generic collision search is offline work, done before anything is signed. Ed25519 instead hashes $R \Vert A \Vert m$, and $R$ depends on $m$ through the secret nonce. The attacker cannot know $R$ until the signer has produced it, so a collision found in advance is useless: the two messages would have to collide after the signer's unpredictable $R$ is placed in front of them. That is why Ed25519 would stay secure even if SHA-512 lost its collision resistance.

<details><summary>Full program: a colliding prehash transfers a signature, a pure signature does not</summary>

```python title="prehash.py"
# Hash-then-sign loses collision resilience: a toy with a 24-bit prehash.
# For learning only: the weak hash stands in for a hash that has collisions.
import hashlib
from ed25519_toy import keygen, sign, verify

def weak(m):                                  # SHA-512 cut to 3 bytes: collisions are easy
    return hashlib.sha512(m).digest()[:3]

seen, i = {}, 0
while True:                                   # birthday search over "invoice 0", "invoice 1", ...
    m = b"invoice %d" % i
    if weak(m) in seen:
        break
    seen[weak(m)] = m
    i += 1
m1, m2 = seen[weak(m)], m
print("collision after", i + 1, "messages:", m1, m2)

seed = bytes(range(32, 64))
A = keygen(seed)[2]
sig_ph = sign(seed, weak(m1))                 # prehashed: sign the 3-byte digest
print("prehashed signature on m1 accepted for m2:", verify(A, weak(m2), sig_ph))
sig_pure = sign(seed, m1)                     # pure: R and c both see the whole message
print("pure signature on m1 accepted for m2:", verify(A, m2, sig_pure))
```

```text output-of="prehash"
collision after 7524 messages: b'invoice 3470' b'invoice 7523'
prehashed signature on m1 accepted for m2: True
pure signature on m1 accepted for m2: False
```

</details>

The program cuts SHA-512 to 24 bits, so the birthday search finds a collision after a few thousand messages. A signature on the short digest of one invoice is accepted for the other. The pure signature is rejected, because its nonce and its challenge both depend on the whole message.

## Pure, prehashed and with context {#variants}

RFC 8032 defines three versions of Ed25519.

- **Ed25519**, called pure, is the scheme described so far. The signer reads the message twice, once to derive $r$ and once to compute $c$, so a very large message has to be stored or read again.
- **Ed25519ph** signs the 64-byte SHA-512 digest of the message in place of the message. The signer reads the message only once, which suits large files and streaming data. The price is collision resilience: a collision in SHA-512 would now transfer a signature, exactly as in the program above.
- **Ed25519ctx** adds a context string of up to 255 bytes to both hashes. A signature made under one context does not verify under another, even with the same key. This is **domain separation**, and it is the right tool when one key must serve several protocols, so that a signature produced for one protocol cannot be replayed into another.

Ed25519ph and Ed25519ctx put a fixed prefix in front of both hash inputs that names the variant, so a signature of one variant never verifies as another. Pure Ed25519 is by far the most deployed. Choose Ed25519ph only when the message cannot be read twice, and give each protocol either its own key or its own context.

<Quiz id="q4" />

## Which signatures count as valid {#validity}

For honest signatures every correct implementation agrees. On crafted inputs they can disagree, for two reasons.

The first is **encodings**. A $y$-coordinate is meant to lie in $[0, p)$, but 255 bits can hold values up to $2^{255} - 1$, so a few points have a second, non-canonical encoding with $y \ge p$. The scalar $s$ has the same problem. Because $[s + \ell]B = [s]B$, anyone can turn a valid $(R, s)$ into a different valid-looking $(R, s + \ell)$ unless the verifier requires $s < \ell$. The original specification left some of these cases open, and RFC 8032 closed them: it requires $s < \ell$ and canonical encodings.

The second is the **cofactor**. A signer who knows $a$ can add a small-order point $T$ to $R$ on purpose. Three verification rules then give different answers:

| Rule | Equation | Typical use |
|---|---|---|
| Cofactorless | $[s]B = R + [c]A$ | most RFC 8032 libraries |
| Cofactored | $[8][s]B = [8]R + [8][c]A$ | ZIP-215 (Zcash), batch verifiers |
| Strict | cofactorless, and $[\ell]R$ and $[\ell]A$ neutral | verifiers that want the narrowest rule |

RFC 8032 writes the cofactored equation and allows the cofactorless one as sufficient, and most of its implementations check the cofactorless form. ZIP-215, written for the Zcash blockchain, chooses the cofactored equation, accepts non-canonical point encodings and still requires $s < \ell$. It is the most permissive of the three rules, and it is specified to the bit so that every node gives the same answer.

<details><summary>Full program: one signature, three verdicts</summary>

```python title="cofactor.py"
# One signature, three verification rules (toy Ed25519, for learning only).
from ed25519_toy import B, L, O, H_int, add, decode, encode, equal, keygen, scalarmult, verify

def order8_point():                           # [L]P lands in the 8 small points; find one of order 8
    y = 2
    while True:
        P = decode(y.to_bytes(32, "little"))
        if P is not None:
            T = scalarmult(L, P)
            if not equal(scalarmult(4, T), O):
                return T
        y += 1

T = order8_point()
print("[4]T neutral:", equal(scalarmult(4, T), O), "| [8]T neutral:", equal(scalarmult(8, T), O))

seed, m = bytes(32), b"block 7"
a, prefix, A = keygen(seed)
print("[a]T for the clamped a is neutral too:", equal(scalarmult(a, T), O))

r = H_int(prefix, m) % L                      # a signer who adds T to R on purpose
Rb = encode(add(scalarmult(r, B), T))
c = H_int(Rb, A, m) % L
sig = Rb + ((r + c * a) % L).to_bytes(32, "little")
s, R = int.from_bytes(sig[32:], "little"), decode(Rb)
lhs, rhs = scalarmult(s, B), add(R, scalarmult(c, decode(A)))
print("cofactorless [s]B = R + [c]A:      ", verify(A, m, sig))
print("cofactored [8][s]B = [8](R + [c]A):", equal(scalarmult(8, lhs), scalarmult(8, rhs)))
print("strict, also needs [L]R neutral:   ", equal(scalarmult(L, R), O) and equal(lhs, rhs))
```

```text output-of="cofactor"
[4]T neutral: False | [8]T neutral: True
[a]T for the clamped a is neutral too: True
cofactorless [s]B = R + [c]A:       False
cofactored [8][s]B = [8](R + [c]A): True
strict, also needs [L]R neutral:    False
```

</details>

The program builds such a signature: $R = [r]B + T$ with $T$ of order 8. The cofactorless and strict rules reject it, and the cofactored rule accepts it, because multiplying by 8 removes $T$.

For TLS, SSH or software signing this split is harmless, since nobody is fooled about who signed. In a blockchain it is serious. If two node implementations disagree about one signature, they disagree about whether a block is valid, and the network can split into two chains. Such interoperability bugs between Ed25519 libraries have been found in practice, which is why consensus systems pin one rule exactly.

> [!DEEPER] Going deeper
> Batch verification, the next topic, is one more reason to prefer the cofactored rule. Suppose $R_1$ carries a small-order component $T$. A single cofactorless check rejects the signature. In a batch the component appears as $[z_1]T$, which is the neutral element whenever the random weight $z_1$ is a multiple of the order of $T$. With $T$ of order 8 that happens for one weight in eight, so the batch verdict would depend on the random choice. With the cofactored equation both checks discard $T$, and a batch accepts exactly what single verification accepts.

## Verifying many signatures at once {#batch}

A blockchain node that receives a block with thousands of transactions must check thousands of signatures. Checking each one separately costs about two scalar multiplications per signature, $2n$ for $n$ signatures. **Batch verification** checks all of them together.

Take $n$ signatures $(R_i, s_i)$ on messages $m_i$ under keys $A_i$, with challenges $c_i$. Choose independent random 128-bit weights $z_1, \dots, z_n$ and check the single equation

$$
\Big[\textstyle\sum_i z_i s_i\Big]B = \sum_i [z_i]R_i + \sum_i [z_i c_i]A_i .
$$

It is the sum of the individual equations, each multiplied by its weight, so it holds whenever every signature is valid. The right side is one large **multi-scalar multiplication**, a sum of many terms $[k_j]P_j$. Algorithms by Straus (for a few terms) and Pippenger (for many) share the doublings between all the terms, so the whole batch costs about $n + 1$ scalar multiplications instead of $2n$.

The weights must be random. With all $z_i = 1$, two invalid signatures whose errors cancel pass the batch: add 5 to $s_1$ and subtract 5 from $s_2$, and the sum $\sum s_i$ does not change. With random weights the errors are multiplied by unpredictable numbers and almost never cancel.

> [!PROOF]
> Suppose signature 1 is invalid, so $D_1 = [s_1]B - R_1 - [c_1]A_1$ is not the neutral element, and assume every point lies in the subgroup of prime order $\ell$. The batch equation says $\sum_i [z_i]D_i = \mathcal{O}$. Fix all weights except $z_1$. The equation becomes $[z_1]D_1 = Q$ for a fixed point $Q$. Since $D_1$ has prime order $\ell$, the map $z \mapsto [z]D_1$ is one to one on $\{0, \dots, \ell - 1\}$, so at most one value of $z_1$ satisfies it. The weight $z_1$ is uniform over $2^{128}$ values, all below $\ell$, so the batch passes with probability at most $2^{-128}$ and fails with probability at least $1 - 2^{-128}$.

```python title="batch.py"
# Batch verification with random 128-bit weights (toy, for learning only).
import random
from ed25519_toy import B, L, O, H_int, add, decode, equal, keygen, scalarmult, sign

def batch_ok(items, z):         # [sum z*s]B == sum [z]R + sum [z*c]A ?
    left, right = 0, O
    for (A, m, sig), zi in zip(items, z):
        c = H_int(sig[:32], A, m) % L
        left += zi * int.from_bytes(sig[32:], "little")
        R, Ap = decode(sig[:32]), decode(A)
        right = add(right, add(scalarmult(zi, R), scalarmult(zi * c % L, Ap)))
    return equal(scalarmult(left % L, B), right)

msgs = [b"tx %d" % i for i in range(8)]
seeds = [bytes([i]) * 32 for i in range(8)]
items = [(keygen(sd)[2], m, sign(sd, m)) for sd, m in zip(seeds, msgs)]
rng = random.Random(2026)       # repeatable here; real code draws z from os.urandom
z = [rng.getrandbits(128) for _ in items]
print("8 valid signatures, random z:", batch_ok(items, z))
def shift_s(A, m, sig, delta):  # add delta to s: the signature becomes invalid
    s = (int.from_bytes(sig[32:], "little") + delta) % L
    return A, m, sig[:32] + s.to_bytes(32, "little")
bad = [shift_s(*items[0], 5), shift_s(*items[1], -5)] + items[2:]
print("two bad ones that cancel, all z = 1:", batch_ok(bad, [1] * 8))
print("the same two, random z:", batch_ok(bad, z))
```

```text output-of="batch"
8 valid signatures, random z: True
two bad ones that cancel, all z = 1: True
the same two, random z: False
```

The toy computes every term separately, so it shows the logic and none of the speed. A failed batch says only that some signature is bad; the verifier then checks them one at a time, or splits the batch in halves, to find which.

Batch verification pays off wherever one machine checks many signatures: blockchain nodes validating blocks, auditors of Certificate Transparency logs, which hold signed records of issued TLS certificates, and Tor relays checking signed directory documents. ECDSA has no easy batch method. Its signature carries only $r$, the $x$-coordinate of the nonce point reduced modulo the group order, and the verifier compares numbers modulo that order instead of points, so there is no group equation to add up.

<Quiz id="q5" />

## Short signatures and small devices {#bls-and-devices}

Some systems care more about signature size than about speed. The **BLS** scheme of Boneh, Lynn and Shacham (2001) makes a signature a single group element, $\sigma = [a]H(m)$, where $H$ hashes the message to a point of the curve. Verification uses a **pairing**, a map $e$ with $e([x]P, [y]Q) = e(P, Q)^{xy}$, and checks $e(\sigma, G) = e(H(m), A)$. On the pairing-friendly curve BLS12-381 a signature takes 48 bytes, against 64 for Ed25519, and many BLS signatures can be merged into one, as the last section shows. Pairings are expensive, though: a BLS verification is an order of magnitude or more slower than an Ed25519 verification. Systems short of bandwidth or storage choose BLS, and systems short of computing power choose EdDSA.

At the other end are microcontrollers. An estimate shows what an Ed25519 verification costs there. A single pass over the 253 bits of $s$ and $c$ needs 253 doublings and, on average, an addition at the three quarters of bit positions where $s$ or $c$ has a 1, about 190 additions. In extended coordinates each step costs about 9 field multiplications, so the total is about $(253 + 190) \cdot 9 \approx 4000$ field multiplications. On a 32-bit processor such as an ARM Cortex-M4, a 255-bit number fills 8 words, and a schoolbook field multiplication needs $8 \cdot 8 = 64$ word products. That gives about $4000 \cdot 64 = 256\,000$ word products.

RSA-3072 verification with $e = 65537$ needs only 17 modular multiplications, but each one works on 96-word numbers and costs about $2 \cdot 96^2 = 18\,432$ word products for the product and its reduction. The total is about $17 \cdot 18\,432 = 313\,344$ word products. RSA does far fewer operations on far larger operands, and the two end up in the same range, with ECC often the faster on small processors. On 8-bit microcontrollers, implementations usually work with the $x$-coordinate alone and a Montgomery ladder, which needs little memory.

## Ed448 and the libraries {#ed448}

RFC 8032 defines a second instance, **Ed448**, for applications that want a larger security margin. Its curve, Ed448-Goldilocks, was proposed by Mike Hamburg in 2015. It is the Edwards curve $x^2 + y^2 = 1 + d\,x^2y^2$ with $d = -39081$ over the prime $p = 2^{448} - 2^{224} - 1$, and its security level is about 224 bits. The cofactor is 4, so clamping clears only the two lowest bits. The hash is SHAKE256, the extendable-output function of the SHA-3 family, which can produce as many output bytes as asked for; Ed448 asks for 114.

| | Ed25519 | Ed448 |
|---|---|---|
| Security level | about 128 bits | about 224 bits |
| Field prime | $2^{255} - 19$ | $2^{448} - 2^{224} - 1$ |
| Cofactor | 8 | 4 |
| Hash | SHA-512 | SHAKE256 |
| Encoded point (public key, $R$) | 32 B | 57 B |
| Signature $(R, s)$ | 64 B | 114 B |

> [!DEEPER] Going deeper
> The Goldilocks prime has the form $\varphi^2 - \varphi - 1$ with $\varphi = 2^{224}$. Split a field element into two 224-bit halves, $x = x_0 + x_1\varphi$. Then a product needs only three half-size multiplications in Karatsuba's style, and the reduction uses $\varphi^2 \equiv \varphi + 1$, which is a few additions. As a result, multiplication modulo this 448-bit prime costs about as much as multiplication modulo a generic 384-bit prime.

Ed25519 is supported almost everywhere: OpenSSL since 2018, libsodium, BoringSSL (and with it Chrome and Android), the Go standard library and the Rust crate ed25519-dalek. Ed448 has fewer implementations, OpenSSL among them. Ed25519 is two to three times faster, and its 128-bit security is enough for most purposes. Ed448 is for systems that must stay secure for decades or that follow a policy asking for more than 128 bits.

## Speed: who signs and who verifies {#speed}

The table gives rough timings for one core of a current desktop or server processor. Exact values depend on the machine and the library, but the proportions are stable.

| Scheme | Sign | Verify | Keygen |
|---|---|---|---|
| RSA-2048 | 2 ms | 0.1 ms | 100 ms |
| RSA-3072 | 5 ms | 0.2 ms | 500 ms |
| ECDSA P-256 | 0.1 ms | 0.3 ms | 0.1 ms |
| Ed25519 | 0.05 ms | 0.15 ms | 0.05 ms |

RSA is lopsided. Verification uses the small public exponent $e = 65537$ and is fast. Signing uses the full-length private exponent and is 20 times slower for RSA-2048. Key generation must find two large random primes, testing many candidates, which makes it the slowest operation of all. The elliptic-curve schemes are balanced, and Ed25519 is the fastest of them, signing 40 times faster than RSA-2048. RSA-2048 still verifies one and a half times faster than Ed25519.

The workload decides which property matters. A software update is signed once and verified on millions of devices, which suits RSA's fast verification. A TLS server signs during every handshake, so ECC wins there, and blockchains, which store and verify every transaction everywhere, favour ECC for its speed and size together.

Hardware changes the absolute numbers. Vector units such as ARM NEON and x86 AVX-512 compute several field multiplications at once and speed up elliptic-curve code by a small factor. Smart cards and secure elements have arithmetic coprocessors but run at low clock rates, and a single signature can take a noticeable fraction of a second.

## Size: keys, signatures and TLS certificate chains {#sizes}

All rows of this table are at the 128-bit level except Ed448.

| Scheme | Public key | Private key | Signature |
|---|---|---|---|
| RSA-3072 | 384 B | 384 B or more | 384 B |
| ECDSA P-256 | 33 B | 32 B | 64 B |
| Ed25519 | 32 B | 32 B | 64 B |
| Ed448 (224-bit) | 57 B | 57 B | 114 B |

At the same security level, elliptic-curve signatures are 6 times smaller than RSA signatures ($384/64$) and public keys 12 times smaller ($384/32$).

Size matters most in TLS. During a TLS 1.3 handshake the server presents a chain of two or three TLS certificates, each carrying a public key and the signature of its issuer. Counting only those two fields in a chain of three certificates gives, for RSA-3072,

$$3 \cdot (384 + 384) = 2304 \text{ bytes},$$

and for ECDSA P-256

$$3 \cdot (33 + 64) = 291 \text{ bytes},$$

about 8 times less. Fewer bytes mean lower latency on slow mobile links. On constrained networks the gap is larger. DTLS over 6LoWPAN runs on the low-power IEEE radios used by Zigbee and Thread, whose frames hold at most 127 bytes. The RSA fields alone fill at least 19 frames before any header, against 3 for ECDSA, and with headers RSA TLS certificates need dozens of packets.

<Quiz id="q6" />

## Post-quantum signatures and hybrids {#post-quantum}

Shor's algorithm (1994) solves factoring and discrete logarithms in polynomial time on a large quantum computer. It breaks every scheme of this chapter: RSA, Schnorr, DSA, ECDSA and EdDSA alike. NIST has chosen three replacements:

- **ML-DSA** (FIPS 204, from CRYSTALS-Dilithium) rests on module lattices. Its public keys take 1.3 to 2.6 KB and its signatures 2.4 to 4.6 KB across the parameter sets.
- **SLH-DSA** (FIPS 205, from SPHINCS+) is built only from hash functions. Its keys are tiny, 32 to 64 bytes, but its signatures take from 7.9 KB up to 49.9 KB.
- **FN-DSA** (from Falcon, being standardised as FIPS 206) uses NTRU lattices. Public keys take 0.9 to 1.8 KB and signatures 0.7 to 1.3 KB.

ML-DSA is the main recommendation: it is fast, reasonably compact and simple to implement safely. SLH-DSA is the most conservative choice, since its security rests only on the hash function. FN-DSA has the smallest lattice signatures, but its signing uses floating-point sampling that is hard to implement in constant time. At the 128-bit level the sizes compare as follows.

| Scheme | Signature | Public key | Sum |
|---|---|---|---|
| Ed25519 | 64 B | 32 B | 96 B |
| FN-DSA-512 | 666 B | 897 B | 1563 B |
| ML-DSA-44 | 2420 B | 1312 B | 3732 B |
| SLH-DSA-128s | 7856 B | 32 B | 7888 B |

![A bar chart with a logarithmic byte axis from 10 to 10,000. For each of four schemes a pair of bars shows the public key and the signature. Ed25519: 32 and 64. FN-DSA-512: 897 and 666. ML-DSA-44: 1312 and 2420. SLH-DSA-128s: 32 and 7856. A note says that the post-quantum totals are 16 to 82 times the Ed25519 total of 96 bytes.](figures/sizes.svg)

*Figure 3. Public key and signature sizes at the 128-bit level, on a logarithmic scale.*

Against Ed25519's 96 bytes, the post-quantum totals are 16 to 82 times larger. That growth is the main obstacle to migration: TLS certificate chains grow by kilobytes, and protocols with small packets need fragmentation.

During the transition many systems use **hybrid signatures**: the signer signs the same message with a classical scheme and a post-quantum scheme and sends both. An upgraded verifier checks both signatures, so a forger must break both schemes. A legacy verifier checks only the classical one and keeps working. The IETF is standardising such composite signatures for X.509 TLS certificates and for CMS, the format of signed e-mail and documents.

<Quiz id="q7" />

## Choosing a scheme {#choosing}

| Scheme | Where it is deployed |
|---|---|
| RSA-PSS | X.509 TLS certificates and handshakes, Windows Authenticode code signing, signed PDF files |
| ECDSA P-256 | widely used for TLS server keys, AWS, Google Cloud; secp256k1 in Bitcoin and Ethereum |
| Ed25519 | SSH (the OpenSSH default since 9.5), Tor, Signal, signify, minisign |
| Ed448 | optional in TLS 1.3 and OpenSSL, little used |
| ML-DSA | early hybrid TLS certificates |

For a new system the recommendations are short. Use **Ed25519** by default. Use **ECDSA P-256** when NIST compliance or interoperability requires it, with deterministic nonces from RFC 6979. Use **RSA-PSS** with keys of 3072 bits or more when legacy systems demand RSA. Use **Ed448** when the security target is 224 bits. When quantum attackers are part of the threat model, use **ML-DSA**, or **SLH-DSA** if the security must rest on the most conservative assumption available.

![A decision tree. The first question is: is post-quantum security needed? If no, the second question is: is legacy compatibility needed? No leads to Ed25519; yes leads to two leaves: NIST environments use ECDSA P-256, RSA environments use RSA-PSS with 3072 or more bits. If post-quantum security is needed, the next question is: is the most conservative assumption required? No leads to ML-DSA, yes leads to SLH-DSA.](figures/choose.svg)

*Figure 4. Choosing a signature scheme.*

Three mistakes are common. Choosing ECC without a plan for the post-quantum transition leaves keys that a future quantum computer will break. Assuming that post-quantum signatures fit wherever Ed25519 fits fails on links with 127-byte frames. Choosing RSA for a workload dominated by signing pays the slowest signing operation of the table.

<Quiz id="q8" />

## Signatures with extra properties {#beyond}

A plain signature proves that one known key holder signed one known message. Several constructions change part of that statement.

- **Blind signatures** (Chaum, 1983): the signer signs without seeing the message. With RSA, the user picks a random $r$ and sends $m' = m\,r^e \bmod N$, the signer returns $\sigma' = m'^d$, and the user computes $\sigma = \sigma' r^{-1} = m^d r\,r^{-1} = m^d$. They serve electronic voting, anonymous credentials and digital cash. Blind Schnorr signatures exist but need more rounds and subtler proofs.
- **Ring signatures** (Rivest, Shamir and Tauman, 2001): the signer proves to be one of $n$ named key holders without revealing which. Monero uses them, and verification takes time proportional to $n$.
- **Aggregate signatures** (Boneh, Gentry, Lynn and Shacham, 2003): $n$ signatures on $n$ messages by $n$ signers merge into one, so storage drops from $n$ signatures to one. BLS aggregates most efficiently, and Ethereum's proof-of-stake attestations rely on it.
- **Group signatures** (Chaum and van Heyst, 1991): any member signs for the group and stays anonymous to verifiers, while a group manager can open a signature and identify the signer.
- **Threshold signatures**: any $t$ of $n$ key holders can sign together, and fewer cannot.
- **Adaptor signatures**: a pre-signature tied to a secret $t$; completing it into a valid signature reveals $t$. Bitcoin atomic swaps and Lightning payment channels use them.

## An exercise: signatures over a small radio {#exercise}

A sensor sends a 20-byte reading together with a signature over one of those low-power radios, whose frames carry at most 127 bytes. Ignoring all headers, how many frames does one signed reading need with Ed25519, FN-DSA-512, ML-DSA-44 and SLH-DSA-128s?

> [!SOLUTION] Show solution
> 1. Add the reading to each signature size: Ed25519 gives $20 + 64 = 84$ bytes, FN-DSA-512 gives $20 + 666 = 686$, ML-DSA-44 gives $20 + 2420 = 2440$ and SLH-DSA-128s gives $20 + 7856 = 7876$.
> 2. Divide by 127 and round up:
>
> $$
> \begin{aligned}
> \lceil 84/127 \rceil &= 1, & \lceil 686/127 \rceil &= 6,\\
> \lceil 2440/127 \rceil &= 20, & \lceil 7876/127 \rceil &= 63.
> \end{aligned}
> $$
>
> 3. Ed25519 fits in one frame. ML-DSA-44 needs 20 and SLH-DSA-128s needs 63, each of which must arrive intact before the reading can be checked. The public keys are not sent with every reading, which is why they do not appear in the count.

The next chapter turns from signatures to key agreement. Its X25519 function runs on the same Curve25519 and clamps its secret scalars exactly as Ed25519 does.
