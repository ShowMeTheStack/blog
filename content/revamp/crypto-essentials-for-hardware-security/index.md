---
title: "Cryptography Essentials for Hardware Security: Keys, Nonces, Security Goals and What Hardware Must Hide"
slug: "crypto-essentials-for-hardware-security"
date: "2026-12-23"
updated: "2026-12-23"
description: "The cryptography a hardware engineer needs before building crypto into silicon: security strength in bits, brute-force and birthday arithmetic, nonces and how hardware breaks them, IND-CPA and ciphertext integrity, Kerckhoffs's principle and the life of a key."
tags: [hardware-security, cryptography, security-strength, birthday-bound, nonce, ind-cpa, authenticated-encryption, key-management]
series: "hardware-security"
series_order: 17
teaches: [hws-security-strength-bits, hws-nonce-and-iv, hws-ind-cpa-and-int-ctxt, hws-kerckhoffs-and-implementation-security, hws-key-lifecycle]
mentions: [symmetric-encryption, public-key, hashes-macs, digital-signatures]
prerequisites: [what-is-hardware-security, cryptography-for-operating-systems]
merged_from: []
---

A hardware engineer rarely designs a cipher, but builds almost everything a cipher depends on: the fuses that hold the key, the random-number generator that made it, the engine that encrypts memory at bus speed, the counters that feed that engine its nonces, and the transistors whose current and timing leak while it runs. Any of these can turn a strong algorithm into a weak system.

This chapter collects the cryptography that the rest of the course leans on. It measures strength in bits and turns it into brute-force time, computes how soon random values repeat, explains what nonces are for and how hardware breaks them, defines what encryption and integrity promise, and follows a key from generation to destruction. Kerckhoffs's principle ties these together: the algorithm is public, so security rests on a key hidden inside hardware that leaks.

**Prerequisites:** [What hardware security is](/what-is-hardware-security) for assets, attackers and the [root of trust](/what-is-hardware-security#root-of-trust), and [Cryptography for operating systems](/cryptography-for-operating-systems) for ciphers, modes, RSA, hashes, MACs and signatures worked by hand.

## The toolbox in two paragraphs {#toolbox}

A [symmetric cipher](/cryptography-for-operating-systems#symmetric) uses one secret key in both directions. A **block cipher** such as AES is a keyed permutation: under a key it maps each 128-bit input block to a 128-bit output block, and the same key inverts it. A [mode of operation](/cryptography-for-operating-systems#modes) applies the block cipher to longer data, and a stream cipher, or a block cipher in counter mode, XORs the data with a keystream. Symmetric primitives are small and fast, so hardware uses them for bulk work: encrypting memory, disks and links at line rate. [Public-key cryptography](/cryptography-for-operating-systems#public-key) uses a key pair, a public key that anyone may use to encrypt or verify and a private key that alone can decrypt or sign. [RSA and elliptic-curve operations](/public-key-operations-in-hardware) are far slower, so hardware uses them for rare, high-value steps: verifying the signature on a boot image, agreeing on a session key, or proving the chip's identity.

A [hash function](/cryptography-for-operating-systems#hashes) maps any input to a fixed-size digest for which collisions are hard to find. A [MAC](/cryptography-for-operating-systems#mac) is a keyed checksum, called a **tag**, that only holders of the key can compute, so it proves integrity and origin between parties that share a key. A [digital signature](/cryptography-for-operating-systems#signatures) does the same with a public verification key, so anyone can check it and only the signer can make it. The rest of this chapter covers what the operating-systems view leaves out: how strength is measured, how much use a key can bear, and what a hardware design must do so that the mathematics keeps its promises.

## Security strength in bits {#strength}

Datasheets list "AES-256", "RSA-2048" and "P-256", and the numbers in those names cannot be compared with each other. A 2048-bit RSA key is far weaker than a 256-bit AES key, and a 256-bit elliptic-curve key is about as strong as a 128-bit AES key. Engineers therefore compare algorithms on one scale, the security strength.

> [!DEFINITION] Security strength
> An algorithm with a given key size provides **$X$ bits of security** if breaking it takes about as much work as trying every key of an ideal $X$-bit symmetric cipher, one with no shortcut better than exhaustive search. Such a search takes $2^{X-1}$ trials on average.

The average follows from the order of the search. The attacker tries keys one after another, and the right key is equally likely to sit at any position, so the expected position is $(2^X + 1)/2$, which is about $2^{X-1}$. A toy 4-bit key has 16 values and is found after 8.5 trials on average.

NIST's key-management recommendation, SP 800-57 Part 1 (revision 5, 2020), lists the algorithms and key sizes that give comparable strength:

| Bits | Symmetric | RSA modulus | Curve size | Hash (collisions) |
|---|---|---|---|---|
| ≤ 80 | two-key triple DES | 1024 | 160-223 | SHA-1 |
| 112 | three-key triple DES | 2048 | 224-255 | SHA-224 |
| 128 | AES-128 | 3072 | 256-383 | SHA-256 |
| 192 | AES-192 | 7680 | 384-511 | SHA-384 |
| 256 | AES-256 | 15360 | 512 and more | SHA-512 |

The columns grow at different rates because the best attacks differ. Factoring an RSA modulus has sub-exponential algorithms (the number field sieve), so the modulus must grow fast: matching AES-256 takes 15360 bits. The best known attack on an elliptic curve of $f$ bits is a generic square-root search (Pollard's rho), so the strength is about $f/2$, and a 256-bit curve gives 128 bits. A hash of $n$ bits resists collisions only to about $n/2$ bits for the reason given in [the birthday bound](#birthday), which is why SHA-256 sits in the 128-bit row.

The same recommendation also schedules these strengths. Strengths below 112 bits may no longer be used to apply protection; 112 bits is acceptable through 2030; from 2031 new protection needs at least 128 bits.

**The weakest link sets the strength.** The recommendation gives its own example: a key generated with 256 bits of strength and used with AES-256 provides 256 bits, but if that key is wrapped (encrypted for storage or transport) with AES-128, the combination provides only 128. In a chip, a 256-bit memory-encryption key delivered under RSA-2048 is worth 112 bits, and a 128-bit key built from 40 bits of real randomness is worth 40.

<Quiz id="q1" />

<Quiz id="q2" />

> [!DEEPER] Going deeper
> The recommendation notes that its estimates will change significantly once quantum computers become practical. Grover's algorithm searches $2^n$ keys in about $2^{n/2}$ quantum steps, which would halve the strength of a symmetric key. The steps are slow and parallelise poorly, but it is the reason AES-256 is the conservative choice for data that must stay secret for decades. Shor's algorithm factors and computes discrete logarithms in polynomial time, so RSA and elliptic curves fall at every key size. NIST published the first post-quantum standards in 2024: ML-KEM (FIPS 203) for key establishment, and ML-DSA (FIPS 204) and the hash-based SLH-DSA (FIPS 205) for signatures. Their hardware implementations bring new side-channel and fault targets, which later chapters treat with the same tools as AES.

### Brute force as arithmetic {#brute-force}

To feel what the bits mean, fix a generous rate: $10^{18}$ keys per second, a billion chips each testing a billion keys per second. The program below divides the key space by that rate.

```python title="brute.py"
# How long does it take to try every key? Exhaustive search at a fixed rate.
RATE = 10**18                          # keys per second: 10^9 chips, 10^9 keys/s each
YEAR = 365.25 * 24 * 3600              # seconds in a year

def show(seconds):
    if seconds < 2 * 86400:
        return f"{seconds:.3g} s"
    if seconds < YEAR:
        return f"{seconds / 86400:.3g} days"
    return f"{seconds / YEAR:.3g} years"

for bits in (56, 64, 80, 112, 128, 192, 256):
    keys = 2**bits
    print(f"{bits:3d}-bit key: all keys {show(keys / RATE):>15},"
          f" on average {show(keys / 2 / RATE):>15}")

# The 1998 DES Cracker: its average rate and the keys it had tried (published)
rate, tried = 88_803_604_509, 17_902_806_669_197_312
print(f"DES Cracker: all 2^56 keys in {show(2**56 / rate)},"
      f" share searched {tried / 2**56:.1%}")
```

```text id="brute-out"
 56-bit key: all keys        0.0721 s, on average         0.036 s
 64-bit key: all keys          18.4 s, on average          9.22 s
 80-bit key: all keys         14 days, on average          7 days
112-bit key: all keys  1.65e+08 years, on average  8.23e+07 years
128-bit key: all keys  1.08e+13 years, on average  5.39e+12 years
192-bit key: all keys  1.99e+32 years, on average  9.95e+31 years
256-bit key: all keys  3.67e+51 years, on average  1.83e+51 years
DES Cracker: all 2^56 keys in 9.39 days, share searched 24.8%
```

At this rate a 56-bit DES key falls in a fraction of a second and an 80-bit key in two weeks. A 112-bit key takes about 165 million years and a 128-bit key about $1.08 \times 10^{13}$ years. Every extra bit doubles the time, so going from 64 to 128 bits multiplies it by $2^{64}$, and no improvement in chips closes a gap of that size.

Brute force is a hardware question, decided by keys per second per chip and per watt. In July 1998 the Electronic Frontier Foundation's DES Cracker, a machine of custom chips that cost under 250,000 dollars, found a DES key in 56 hours, testing about 88.8 billion keys per second on average. The last line of the output shows that the full key space would have taken it 9.39 days and that it found the key after searching 24.8% of it, earlier than the 50% expected on average.

Key length is only an upper bound. The strength of a key is also limited by how much randomness went into it.

**Problem.** A sensor node derives its AES-128 key from a 20-bit seed, the low bits of a cycle counter read at boot. An attacker who knows the derivation can test a million seeds per second on one laptop. How long does the full search take, and what is the key's security strength?

> [!SOLUTION] Show solution
>
> 1. Every key the device can produce comes from one of the seeds, so only the seeds need searching:
>
>    $$2^{20} = 1\,048\,576 \text{ seeds}.$$
>
> 2. At $10^6$ seeds per second the full search takes
>
>    $$\frac{1\,048\,576}{10^6} \approx 1.05 \text{ s}.$$
>
> 3. The key has 128 bits but only 20 bits of strength. Key generation needs a [true random number generator](/true-random-number-generators) with enough entropy, a requirement the [key lifecycle](#lifecycle) returns to.

## How soon random values repeat: the birthday bound {#birthday}

Hardware draws random values constantly: nonces, initialisation vectors, per-boot keys, randomised cache indices. Many designs fail when two of those values happen to coincide, and coincidences come much sooner than intuition suggests.

The classic example: in a room of 23 people, the chance that two share a birthday is 50.7%, although there are 365 possible days. With 23 people there are $23 \cdot 22 / 2 = 253$ pairs, and each pair matches with probability $1/365$. The number of pairs grows with the square of the number of people, which is why a match comes so soon; the derivation below turns the pair count into a probability.

**The derivation.** Draw $q$ values independently and uniformly from $N$ possibilities. The second value differs from the first with probability $1 - 1/N$, the third differs from both with probability $1 - 2/N$, and so on, so

$$
\Pr[\text{all distinct}] = \prod_{i=1}^{q-1} \left(1 - \frac{i}{N}\right).
$$

For small $x$, $1 - x \approx e^{-x}$, and the exponents add up to $\sum i/N = q(q-1)/(2N)$:

$$
\Pr[\text{collision}] \approx 1 - e^{-q(q-1)/(2N)}.
$$

Setting this to one half gives $q(q-1) = 2N \ln 2$, so a repeat becomes more likely than not after about $q \approx \sqrt{2 \ln 2}\,\sqrt{N} \approx 1.18\sqrt{N}$ draws. For $n$-bit values, $N = 2^n$, and that is about $1.18 \cdot 2^{n/2}$. After exactly $2^{n/2}$ draws the exponent is about $1/2$, so the probability is $1 - e^{-1/2} \approx 0.393$ for every $n$.

```python title="birthday.py"
# The birthday bound: how soon do random values repeat?
from math import expm1, log, sqrt

def exact(q, N):                       # 1 - (1 - 1/N)(1 - 2/N)...(1 - (q-1)/N)
    distinct = 1.0
    for i in range(1, q):
        distinct *= 1 - i / N
    return 1 - distinct

def approx(q, N):                      # 1 - exp(-q(q-1)/(2N))
    return -expm1(-q * (q - 1) / (2 * N))

def q_half(N):                         # q(q-1)/(2N) = ln 2, solved for q
    return (1 + sqrt(1 + 8 * N * log(2))) / 2

print(f"365 days: q = 23, exact {exact(23, 365):.4f}, approx {approx(23, 365):.4f}")
q = round(q_half(2**32))
print(f"n = 32: q = {q}, exact {exact(q, 2**32):.4f}, approx {approx(q, 2**32):.4f}")
for n in (32, 64, 96):
    N = 2**n
    print(f"n = {n}: 50% after {q_half(N):.3g} values"
          f" ({q_half(N) / 2**(n / 2):.3f} x 2^{n // 2}),"
          f" after 2^32 values {approx(2**32, N):.3g}")
```

```text id="birthday-out"
365 days: q = 23, exact 0.5073, approx 0.5000
n = 32: q = 77163, exact 0.5000, approx 0.5000
n = 32: 50% after 7.72e+04 values (1.177 x 2^16), after 2^32 values 1
n = 64: 50% after 5.06e+09 values (1.177 x 2^32), after 2^32 values 0.393
n = 96: 50% after 3.31e+14 values (1.177 x 2^48), after 2^32 values 1.16e-10
```

The approximation is slightly low for 365 days and exact to four places for 32-bit values. Random 32-bit values repeat after about 77,000 draws, and 64-bit values after about five billion. After $2^{32}$ random 64-bit values the chance of a repeat is 0.393, while $2^{32}$ random 96-bit values repeat with probability $1.16 \times 10^{-10}$.

![A chart of the work, on a logarithmic scale, against the size n in bits. The brute-force line rises one unit per bit and the birthday line half a unit per bit. Dashed lines mark the work done in a second, a year and a billion years at a billion billion operations per second.](figures/strength-scale.svg)

*Figure 1. Exhaustive search against the birthday bound. A collision among $n$-bit values costs about the square root of searching an $n$-bit key.*

Figure 1 puts both curves on one scale. Three consequences matter to hardware designers.

- **Hash collisions.** A collision in an $n$-bit hash is found after about $2^{n/2}$ evaluations, so SHA-256 gives 128 bits of collision resistance, the hash column of the strength table.
- **64-bit block ciphers.** Triple DES and other older ciphers have 64-bit blocks. In CBC mode two equal ciphertext blocks reveal the XOR of two plaintext blocks, and after $2^{32}$ blocks of 8 bytes, only 32 GiB of data, such a repeat has a 39% chance. In 2016 Bhargavan and Leurent (ACM CCS) turned this into practical attacks on HTTPS and OpenVPN connections that used 64-bit block ciphers.
- **Random nonces.** A 64-bit random nonce repeats after a few billion uses. For GCM with random 96-bit IVs, NIST SP 800-38D limits a key to $2^{32}$ encryptions, which keeps the repeat probability near $1.16 \times 10^{-10}$, under the $2^{-32} \approx 2.33 \times 10^{-10}$ the standard allows.

A tag is a different case. Forging a $t$-bit tag by guessing succeeds with probability $2^{-t}$ per attempt, with no square root, which is why memory-integrity engines can accept short tags; [the chapter on MACs](/hashes-macs-and-lightweight-aead#tag-truncation) computes that trade-off.

<Quiz id="q3" />

## Nonces, IVs and counters {#nonces}

Most modern encryption takes a third input besides the key and the data. Using that input wrongly is one of the most common ways a correct cipher ends up in a broken product, and in hardware the input usually comes from a counter or a random-number generator on the chip.

> [!DEFINITION] Nonce and IV
> A **nonce** is a value used at most once with a given key. An **initialisation vector (IV)** is the per-message input a mode of operation takes. Depending on the mode, the IV must be unique (a nonce), or unpredictable to the attacker as well.

Uniqueness and unpredictability are different properties. A counter is unique but predictable. A random value is unpredictable, and unique only with high probability, as [the birthday bound](#birthday) shows. Each mode states which property it needs:

| Mode | Per-message input | Requirement | What goes wrong otherwise |
|---|---|---|---|
| CBC | IV | unpredictable for each message | a chosen-plaintext attacker who knows the next IV can test guesses (the BEAST attack on early TLS) |
| CTR | initial counter block | every counter block unique under the key | the keystream repeats |
| GCM | IV, usually 96 bits | unique under the key | the keystream repeats and tags can be forged |
| XTS | tweak = sector or line address | fixed by the address, by design | the same data at the same address always gives the same ciphertext |

**What reuse does.** In counter mode the ciphertext is $C = P \oplus K$, where $K$ is the keystream. If two messages use the same counter blocks under the same key, the keystream cancels:

$$C_1 \oplus C_2 = (P_1 \oplus K) \oplus (P_2 \oplus K) = P_1 \oplus P_2.$$

With one byte: $P_1 = \mathtt{0x41}$ (the letter A), $P_2 = \mathtt{0x42}$ (B) and keystream byte $\mathtt{0x5c}$ give $C_1 = \mathtt{0x1d}$ and $C_2 = \mathtt{0x1e}$. Their XOR is $\mathtt{0x03}$, which is exactly $P_1 \oplus P_2$, so an attacker who knows or guesses one plaintext reads the other. In GCM the same mistake also exposes the authentication key, so forgeries follow. The chapter on cipher modes works both cases in full, for [counter mode](/cipher-modes-for-memory-and-storage#ctr-reuse) and for [GCM](/cipher-modes-for-memory-and-storage#gcm-reuse).

**How hardware makes nonces, and how each way fails.**

- **A counter register.** It is unique as long as it never goes back. It goes back if it lives in volatile storage and restarts at zero after a reset while the key stays the same; NIST's GCM standard asks implementers to state how IV generation recovers after a loss of power for exactly this reason. It also wraps around: a 32-bit counter incremented once per microsecond returns to zero after $2^{32}\ \mu\text{s} \approx 71.6$ minutes. Restoring an old flash image can roll the counter back, and a fault injected at the right moment can skip an increment. The defences are a monotonic counter in non-volatile storage, a fresh key at every boot, and a re-key before the counter wraps.
- **A random draw.** It needs a working random-number generator and enough bits for the number of uses, and 64 bits are too few at memory speeds, as the [last exercise](#last-exercise) shows.
- **A value derived from the address and a version.** Memory-encryption engines build the counter block from the line's address and a per-line version number that increases on every write, which makes it unique by construction. The versions must be stored somewhere the attacker cannot roll back, or an old line can be replayed with its old version, which [the integrity section](#integrity) takes up.

<Quiz id="q4" />

## What encryption promises: IND-CPA {#ind-cpa}

"Secure encryption" needs a definition precise enough to test a design against. The standard one is a game between a challenger, who holds the key, and an adversary, who knows everything except the key.

> [!DEFINITION] IND-CPA
> The challenger picks a random key $k$. The adversary may ask for the encryption of any messages it likes (a chosen-plaintext oracle). It then submits two messages $m_0$ and $m_1$ of equal length. The challenger flips a secret coin $b$ and returns the challenge $c^* = E(k, m_b)$. The adversary may ask further questions and finally outputs a guess $b'$. Its **advantage** is
> $$\left|\Pr[b' = b] - \tfrac{1}{2}\right|,$$
> and the scheme has **indistinguishability under chosen-plaintext attack** if every efficient adversary's advantage is negligible.

![A sequence diagram between the challenger, who holds a secret random key k, and the adversary, who knows the algorithm. The adversary sends any message m as often as it likes and gets back E(k, m). It sends two messages m0 and m1 of equal length; the challenger flips a secret coin b and returns c* = E(k, m_b); the adversary outputs a guess b-prime and wins if it equals b.](figures/ind-cpa-game.svg)

*Figure 2. The IND-CPA game. The oracle models any way the attacker can make the device encrypt data of its choosing.*

The oracle is realistic for hardware. An attacker who can write to memory makes the memory-encryption engine encrypt chosen data, and one who can send packets makes a network card encrypt them. The equal-length rule admits that encryption may reveal the length of a message.

One consequence follows directly: **no deterministic scheme can be IND-CPA secure.** If the same message always encrypts to the same ciphertext, the adversary asks the oracle for $E(k, m_0)$ and compares it with $c^*$. Secure encryption must therefore be randomised or stateful, and that is the job of the nonce. The program plays the game 1000 times against a toy stream cipher whose keystream is a hash of the key and nonce, a stand-in for AES, which [the next chapter](/aes-inside-out) builds. The scheme is run once with a fixed nonce and once with a fresh random nonce per encryption.

```python title="ind_cpa.py"
# The IND-CPA game against a toy stream cipher, with a fixed nonce and with fresh ones.
import hashlib
import random

rng = random.Random(2026)              # fixed seed: every run prints the same counts
M0, M1 = b"attack at dawn!!", b"attack at dusk!!"

def encrypt(key, nonce, m):            # toy keystream: SHA-256(key || nonce)
    pad = hashlib.sha256(key + nonce).digest()
    return nonce, bytes(x ^ y for x, y in zip(m, pad))

def play(fresh):                       # one game; True if the adversary wins
    key = rng.randbytes(16)
    oracle = lambda m: encrypt(key, rng.randbytes(8) if fresh else bytes(8), m)
    b = rng.randrange(2)               # the challenger's secret coin
    challenge = oracle([M0, M1][b])
    guess = 0 if oracle(M0)[1] == challenge[1] else 1   # ask the oracle about M0
    return guess == b

for fresh in (False, True):
    wins = sum(play(fresh) for _ in range(1000))
    name = "fresh random nonce" if fresh else "fixed nonce       "
    print(f"{name}: won {wins} of 1000, advantage {abs(wins / 1000 - 0.5):.3f}")
```

```text id="ind-cpa-out"
fixed nonce       : won 1000 of 1000, advantage 0.500
fresh random nonce: won 519 of 1000, advantage 0.019
```

With a fixed nonce the adversary wins every game, the largest advantage possible. With fresh nonces its comparison never matches, it always guesses 1 and wins about half the time; 519 wins is 0.019 from one half, about one standard deviation of a fair coin over 1000 games ($\sqrt{0.25/1000} \approx 0.016$).

This matters for memory. Encryption whose only varying input is the address, such as XTS on a memory line, is deterministic for repeated writes to the same address. It is not IND-CPA: an attacker who watches the memory bus sees when a line returns to a value it held before. Designers accept this for speed and space, and [the cipher-modes chapter](/cipher-modes-for-memory-and-storage#xts-limits) measures what it leaks.

> [!DEEPER] Going deeper
> A stronger game, **IND-CCA** (chosen-ciphertext attack), also lets the adversary ask for decryptions of any ciphertext except $c^*$. Counter mode is IND-CPA secure with unique nonces but fails IND-CCA at once: the adversary flips one bit of $c^*$, asks for the decryption, and flips the bit back in the answer to recover $m_b$. That failure is the malleability of the next section seen as a game. For hardware the decryption oracle is realistic too: a device that decrypts whatever sits in memory and acts on it answers decryption queries.

<Quiz id="q5" />

## Encryption does not stop tampering {#integrity}

The chip is the trust boundary: the DRAM and the bus to it lie outside, where an attacker with physical access can read memory left after power-off, sit between the chip and DRAM with a bus interposer, or drive a malicious device that writes memory by DMA. Such an attacker can write as well as read. Confidentiality does nothing to stop a write, and for some modes it lets the attacker make precise changes.

**Malleability.** In counter mode, replacing the ciphertext $C$ by $C \oplus \Delta$ changes the decrypted plaintext to $(C \oplus \Delta) \oplus K = P \oplus \Delta$. The attacker never needs the key or the keystream. It only needs to know where a field sits, and data formats are usually public. Suppose an encrypted memory record reads `role=user;id=7` and the attacker wants `root` in place of `user`, which occupies bytes 5 to 8 counting from 0. It XORs those ciphertext bytes with $\Delta$ = `user` ⊕ `root`.

```python title="ctr_flip.py"
# Flipping bits in counter-mode ciphertext, and an encrypt-then-MAC tag that notices.
import hashlib
import hmac

K_ENC, K_MAC = bytes(range(16)), bytes(range(16, 32))   # toy keys, not secret here
NONCE = bytes(8)

def keystream(n):                      # toy CTR: block i = SHA-256(K_ENC || nonce || i)
    blocks = (hashlib.sha256(K_ENC + NONCE + i.to_bytes(8, "big")).digest()
              for i in range((n + 31) // 32))
    return b"".join(blocks)[:n]

def xor(a, b):
    return bytes(x ^ y for x, y in zip(a, b))

def tag(c):                            # HMAC-SHA-256 over nonce and ciphertext
    return hmac.new(K_MAC, NONCE + c, hashlib.sha256).digest()

p = b"role=user;id=7"
c, t = xor(p, keystream(len(p))), tag(xor(p, keystream(len(p))))
delta = bytes(5) + xor(b"user", b"root") + bytes(5)     # the attacker knows the format
c2 = xor(c, delta)
print("delta      ", delta[5:9].hex(), "flips", sum(bin(d).count("1") for d in delta), "bits")
print("decrypts to", xor(c2, keystream(len(c2))).decode())
print("tag check  ", "accepted" if hmac.compare_digest(t, tag(c2)) else "rejected")
```

```text id="ctr-flip-out"
delta       071c0a06 flips 10 bits
decrypts to role=root;id=7
tag check   rejected
```

Flipping 10 bits of ciphertext turns `user` into `root` in the decrypted record, and the decryption itself raises no error. The tag, a MAC computed over the nonce and the ciphertext with a second key, no longer matches, so the receiver rejects the record before using it.

![The algebra (C xor delta) xor K = P xor delta, above three rows of four byte cells. The plaintext row holds u, s, e, r (the bytes 0x75, 0x73, 0x65, 0x72), the delta row, user xor root, holds the bytes 0x07, 0x1c, 0x0a, 0x06 (in that order), and the decrypted row holds r, o, o, t (the bytes 0x72, 0x6f, 0x6f, 0x74) in the end.](figures/ctr-malleability.svg)

*Figure 3. Bit flipping in counter mode. The attacker chooses the change; the keystream cancels.*

> [!DEFINITION] Integrity of ciphertexts and authenticated encryption
> In the **INT-CTXT** game the adversary has an encryption oracle and wins if it outputs a new ciphertext, one the oracle never returned, that decrypts without error. A scheme has integrity of ciphertexts if every efficient adversary's winning probability is negligible. **Authenticated encryption** is a scheme that is both IND-CPA and INT-CTXT secure.

Bellare and Namprempre proved in 2000 (ASIACRYPT) that IND-CPA together with INT-CTXT implies IND-CCA, so authenticated encryption also defeats the chosen-ciphertext attacks of the previous box. They also analysed the three ways to combine a cipher and a MAC. **Encrypt-then-MAC**, with independent keys and the tag computed over the nonce and the ciphertext, is authenticated encryption when the cipher is IND-CPA secure and the MAC is strongly unforgeable, meaning an attacker cannot produce even a new valid tag for a message it has already seen tagged. MAC-then-encrypt and encrypt-and-MAC are not secure in general, and padding-oracle attacks on TLS later exploited the first of them. Modern designs use an AEAD algorithm (authenticated encryption with associated data) such as GCM or Ascon, which also authenticates data that is sent in the clear, such as a header or a memory address.

For off-chip memory the attacker can mount three active attacks, and each needs something different from the tag.

- **Spoofing** writes forged ciphertext. A tag over the ciphertext stops it.
- **Splicing** copies a valid line and its tag to another address. Including the address in the tagged data, as associated data, stops it.
- **Replay** puts back an old line with its old tag, which was valid once. Neither defence above stops it. The tag must also cover a version number, and the current versions must be kept on chip or protected by a tree whose root is on chip. [Memory integrity and replay protection](/memory-integrity-and-replay-protection) builds that tree.

<Quiz id="q6" />

## Kerckhoffs's principle and the implementation gap {#kerckhoffs}

In 1883 Auguste Kerckhoffs set out requirements for military ciphers, among them that the system must not require secrecy and must be able to fall into the enemy's hands without harm. Shannon restated the idea in 1949 as "the enemy knows the system being used". The algorithm may be public; the key must be secret. There are practical reasons. An algorithm built into millions of devices cannot be changed when it leaks, but a key can, and a public algorithm is studied by many experts before anyone relies on it.

Hardware makes the principle unavoidable, because anything built into silicon can be read out. Crypto-1, the proprietary cipher of the MIFARE Classic contactless cards, used a 48-bit key and was kept secret. In 2008 Nohl, Evans, Starbug and Plötz (USENIX Security) reconstructed it from microscope images of the chip's logic gates, and once public it was broken. A secret design can delay an attacker, but it should never be counted in a strength estimate. In this course the attacker is assumed to know the design down to the netlist, and only keys and fresh random values are secret.

**The gap this course lives in.** Every definition so far treats $E(k, \cdot)$ as a black box that the adversary can only feed inputs and read outputs from. A chip is a grey box, as Figure 4 shows. The time it takes can depend on the key, which Kocher showed for RSA and Diffie-Hellman in 1996 (CRYPTO). Its power draw and electromagnetic field depend on the data it processes, which Kocher, Jaffe and Jun exploited in 1999 (CRYPTO). Its results can be corrupted on purpose: Boneh, DeMillo and Lipton showed in 1997 (EUROCRYPT) that one faulty RSA signature computed with the [Chinese remainder theorem](/public-key-operations-in-hardware#crt) reveals the factors of the modulus. Its caches and predictors are shared with other programs.

![Top panel: a box computing E(k, p) with one input p and one output c, labelled what the definitions assume. Bottom panel, what a chip exposes: the same box with arrows leaving it for time taken, power drawn, EM field and cache state, and an arrow entering it for injected faults through the clock, the supply or a laser.](figures/black-box-grey-box.svg)

*Figure 4. The black box of the security definitions and the grey box of a real chip. Every extra arrow can depend on the key.*

Leakage destroys the brute-force arithmetic because it allows divide and conquer. Suppose the power drawn depends on $S(p_i \oplus k_i)$, the AES substitution of one plaintext byte XORed with one key byte, as it does in the first round (the [next chapter](/aes-inside-out#first-round) introduces this intermediate). The attacker can then test the 256 values of each key byte on its own and check each against the measurements. The 16 bytes of an AES-128 key need at most

$$16 \times 256 = 4096$$

guesses instead of $2^{127}$ on average, a factor of $2^{115}$. The attack leaves the mathematics of AES intact and takes the key from the implementation, one byte at a time.

Closing the gap is the subject of **implementation security**. Its tools are [constant-time code](/timing-as-a-signal-and-cycle-counters#root) and instructions with data-independent timing, masking that splits secrets into random shares, hiding that buries the signal in noise, fault detection, and physical shielding. Its evaluations are leakage tests, fault campaigns and certification schemes such as FIPS 140-3 and Common Criteria. [Side-channel fundamentals](/side-channel-fundamentals), [why power leaks](/why-power-leaks) and [fault models](/fault-models) start the three parts of the course that study these.

<Quiz id="q7" />

## The life of a key {#lifecycle}

If security rests on the key, every step in the key's life must keep it secret, and most steps need hardware. SP 800-57 describes a key as moving through six states: pre-activation, active, suspended, deactivated, compromised and destroyed. A hardware engineer sees the same life as a sequence of design decisions.

![Six stages joined by arrows from top to bottom: generate, provision, store, use, rotate and destroy. Beside each is the hardware it needs: a TRNG feeding a DRBG or derivation from a root key; injection at the factory or creation on chip, wrapped under a key-encryption key; fuses, a wrapped blob in flash or a PUF; a crypto engine with a private key bus, constant time and masked; rotation before counters wrap and at the end of the cryptoperiod; zeroisation on command or tamper, mindful of remanence. A dashed arrow returns from rotate to use.](figures/key-lifecycle.svg)

*Figure 5. The life of a key and the hardware each step needs.*

1. **Generate.** A key must be drawn with full entropy. The standard design is a true random number generator (TRNG) that samples a physical noise source, followed by health tests and a deterministic random bit generator (DRBG) seeded from it, as NIST SP 800-90A, B and C specify. Working keys are often derived from a root key with a key-derivation function, one per purpose, so that a single secret needs protection. The 20-bit seed of the [brute-force problem](#brute-force) is the failure this step prevents. See [true random number generators](/true-random-number-generators).
2. **Provision.** The key reaches the device either by injection at the factory, which exposes it to the factory, or by generation on chip, after which only its public half ever leaves the device. Keys that must travel are wrapped, encrypted under a key-encryption key (KEK).
3. **Store.** The options are one-time-programmable fuses, which survive power-off but can be read by an invasive attacker; a wrapped blob in flash, which is only as safe as the key that wraps it; battery-backed RAM with tamper sensors; and a physically unclonable function (PUF), which re-creates the key from manufacturing variation at each power-up, so that no key is stored while the device is off. A **key hierarchy** keeps only a root key in hardware. The root protects KEKs, which protect data keys, so data keys can be rotated cheaply. See [keys in hardware](/keys-in-hardware) and [PUFs](/physically-unclonable-functions).
4. **Use.** The key should be used where software cannot read it: in a crypto engine that receives the key over a private bus from a key manager, a design called key sideloading. The engine itself must run in constant time and resist power and fault attacks. Use also has limits, such as the $2^{32}$ encryptions per key that GCM allows with random IVs. See [crypto instructions and accelerators](/crypto-instructions-and-accelerators).
5. **Rotate.** A key is replaced at the end of its cryptoperiod, before any counter it feeds can wrap, and at once if compromise is suspected. Rotation needs the old key for a while to decrypt existing data, which is the deactivated state.
6. **Destroy.** Zeroisation overwrites every copy of the key and checks that the overwrite happened, on command or when a tamper sensor fires. Memory keeps data after power is removed, longer when cold. In 2008 Halderman and colleagues (USENIX Security) read disk-encryption keys out of a computer's DRAM after a reboot, the cold-boot attack. [Physical attacks on memory](/physical-attacks-on-memory) covers remanence and its defences.

**Problem.** Which of the steps above need a TRNG while the device is in the field, and for what?

> [!SOLUTION] Show solution
>
> 1. **Generate** needs it for every key created on the device, directly or by seeding the DRBG.
> 2. **Provision** needs it when the device creates its own key pair, and for the ephemeral secrets of a key agreement.
> 3. **Use** needs it for random nonces and IVs, and for the fresh masks of a masked implementation, which must be unpredictable to the attacker.
> 4. **Rotate** needs it whenever the replacement key is created on the device, because rotation runs the Generate step again.
> 5. **Store** with fuses and **destroy** do not need it. A PUF uses manufacturing randomness fixed at fabrication, which is a different source.

<Quiz id="q8" />

## A last exercise: nonces for a memory engine {#last-exercise}

A memory-encryption engine encrypts each 64-byte line in counter mode. The designers propose a 64-bit random nonce per write, stored next to the line, and the engine handles $10^8$ line writes per second. How long until a repeated nonce is more likely than not, and what should they do instead?

> [!SOLUTION] Show solution
>
> 1. From the birthday bound, 64-bit random values reach a 50% chance of a repeat after about
>
>    $$q \approx 1.177 \cdot 2^{32} \approx 5.06 \times 10^{9}$$
>
>    writes, as the program printed.
> 2. At $10^8$ writes per second this takes
>
>    $$\frac{5.06 \times 10^{9}}{10^{8}} \approx 50.6 \text{ s}.$$
>
> 3. A repeated nonce in counter mode leaks the XOR of two lines, so random 64-bit nonces are unusable here. Build the counter block from the line address and a per-line version that increases on every write, which is unique by construction and needs no random draw.
> 4. Check the version width. With 56-bit versions, even if every write went to the same line, wrapping takes
>
>    $$\frac{2^{56}}{10^{8}} \approx 7.21 \times 10^{8} \text{ s} \approx 22.8 \text{ years},$$
>
>    so the key is replaced long before. The versions must be protected against rollback, which brings in the integrity tree.

The next chapter opens the cipher these engines use. [AES inside out](/aes-inside-out) builds AES round by round, and it [locates the first-round value](/aes-inside-out#first-round) $S(p_i \oplus k_i)$ that the divide-and-conquer attacks above depend on.

## Sources {#sources}

- NIST SP 800-57 Part 1 Revision 5, *Recommendation for Key Management: Part 1 - General*, 2020.
- NIST SP 800-38D, "Recommendation for Block Cipher Modes of Operation: Galois/Counter Mode (GCM) and GMAC", 2007.
- Katz and Lindell, *Introduction to Modern Cryptography*, 3rd edition, 2020.
- Paar and Pelzl, *Understanding Cryptography*, 2010.
- Kerckhoffs, "La cryptographie militaire", *Journal des sciences militaires*, 1883.
- Shannon, "Communication Theory of Secrecy Systems", *Bell System Technical Journal*, 1949.
- Bellare and Namprempre, "Authenticated Encryption: Relations among Notions and Analysis of the Generic Composition Paradigm", ASIACRYPT 2000.
- Bhargavan and Leurent, "On the Practical (In-)Security of 64-bit Block Ciphers", ACM CCS 2016.
- Nohl, Evans, Starbug and Plötz, "Reverse-Engineering a Cryptographic RFID Tag", USENIX Security 2008.
- Kocher, "Timing Attacks on Implementations of Diffie-Hellman, RSA, DSS, and Other Systems", CRYPTO 1996.
- Kocher, Jaffe and Jun, "Differential Power Analysis", CRYPTO 1999.
- Boneh, DeMillo and Lipton, "On the Importance of Checking Cryptographic Protocols for Faults", EUROCRYPT 1997.
- Halderman et al., "Lest We Remember: Cold Boot Attacks on Encryption Keys", USENIX Security 2008.
- Electronic Frontier Foundation, "Frequently Asked Questions about the Electronic Frontier Foundation's DES Cracker Machine", 1998.
