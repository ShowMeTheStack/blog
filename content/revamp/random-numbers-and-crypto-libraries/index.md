---
title: "Random Number Generation and Cryptographic Libraries"
slug: "random-numbers-and-crypto-libraries"
date: "2026-12-24"
updated: "2026-12-24"
description: "Where the random bits behind every key and nonce come from, how generators such as Fortuna and the ChaCha20 kernel generators recover from compromise, how Debian's OpenSSL and Dual_EC_DRBG failed, and how to choose a cryptographic library and avoid the six misuses that break most deployments."
tags: [cryptography, random-number-generation, csprng, min-entropy, fortuna, dual-ec-drbg, mersenne-twister, cryptographic-libraries, fernet, nonce-reuse]
series: "cryptography"
series_order: 76
teaches: [crypto-csprng-and-trng, crypto-min-entropy-and-seeding, crypto-hardware-rng-instructions, crypto-entropy-pool-mixing, crypto-fortuna, crypto-chacha20-kernel-rng, crypto-backtracking-resistance, crypto-platform-rng-apis, crypto-mersenne-twister-prediction, crypto-rng-seeding-failures, crypto-dual-ec-drbg, crypto-library-landscape, crypto-library-choice, crypto-fernet, crypto-api-misuse-patterns, crypto-gcm-nonce-reuse-scope]
mentions: [leftover-hash-lemma, nist-sp-800-90a, nist-sp-800-90b, rdrand, rdseed, heartbleed, debian-openssl-bug, libsodium, boringssl, openssl, nacl-crypto-box, aes-gcm, chacha20, blake2s, ecdsa-nonce-reuse, fips-140-3, argon2]
prerequisites: [pseudorandomness, probability-for-cryptographers, chacha20, aes-gcm-and-chacha20-poly1305, password-hashing-and-kdfs, standard-curves-and-key-sizes, hybrid-modes-hpke-and-crypto-inventory]
merged_from: []
---

A saying traced to Benjamin Brewster, a Yale student writing in 1882, observes that theory and practice agree perfectly in theory and part ways in practice. Cryptography keeps proving him right. A scheme with a security proof still falls when its implementation leaks timing, as Kocher showed for RSA in 1996 and Bernstein for AES table lookups in 2005, when its random numbers can be guessed, or when its keys sit in memory in the clear. Timing and cache leaks have their own chapters, [side-channel fundamentals](/side-channel-fundamentals) and [constant-time programming](/constant-time-programming).

This chapter covers two other places where sound mathematics meets fallible engineering. The first half follows random bits from physical noise to the bytes a program reads, and studies the failures that made history, including a standardised generator with a trapdoor. The second half turns to the libraries through which programmers reach the primitives, and to the mistakes that are made at their interfaces. The programs are small models written for learning; real systems use a vetted library and the operating system's generator.

**Prerequisites:** [pseudorandom generators](/pseudorandomness#prg), [statistical distance](/probability-for-cryptographers#statistical-distance), [ChaCha20](/chacha20) and [GCM](/aes-gcm-and-chacha20-poly1305#gcm).

## Where randomness enters a cryptosystem {#why-randomness}

Almost every secret in a protocol starts life as a random number: symmetric keys and private keys, the nonces and IVs of encryption modes, the salts of password hashes, the per-signature value $k$ of DSA and ECDSA, and the blinding factors that hide RSA exponentiations from timing measurements. The security proofs of earlier chapters assume that these values are uniform and unknown to the attacker. If the assumption fails, no other part of the design compensates. A repeated ECDSA nonce [gives away the signing key](/schnorr-dsa-and-ecdsa#nonce-reuse), and a repeated GCM nonce [gives away the authentication key](/aes-gcm-and-chacha20-poly1305#gcm-nonce-reuse).

Two kinds of generator share the work.

> [!DEFINITION] Cryptographically secure pseudorandom generator (CSPRNG)
> A deterministic function $G: \{0,1\}^n \to \{0,1\}^m$ with $m \gg n$ such that, for a uniformly random seed $s$, no efficient adversary who does not know $s$ can distinguish $G(s)$ from $m$ uniform bits with more than negligible advantage.

> [!DEFINITION] True random number generator (TRNG)
> A device that measures a physical process whose outcome cannot be predicted: thermal noise in a resistor, shot noise in a diode, jitter in a free-running oscillator, radioactive decay, or a quantum event such as the path a photon takes at a beam splitter.

A CSPRNG is the [pseudorandom generator](/pseudorandomness#prg) of an earlier chapter put to work. It is fast but needs a seed nobody can guess. A TRNG supplies that seed, but its raw output is biased and, for most discrete noise circuits, slow, on the order of kilobits per second. On-chip sources can be much faster: Intel's raw entropy source runs at about 3 Gbit/s. Practice therefore combines the two in a seed-and-expand pipeline. Noise is collected and condensed into a short seed, and the CSPRNG stretches it into as many bytes as programs ask for, at gigabits per second.

![A top-to-bottom pipeline. Four noise sources at the top (an on-chip noise circuit, interrupt timing, disk timing, user input) feed arrows, labelled slow, biased noise, into a box labelled entropy pool, mixed with a hash. An arrow labelled seed leads down to a box labelled CSPRNG, ChaCha20, rekeyed often. Thick arrows labelled fast, uniform output lead from it to two boxes for the calls getrandom() and os.urandom().](figures/rng-pipeline.svg)

*Figure 1. The seed-and-expand pipeline: slow, biased noise goes in, fast uniform output comes out.*

The hardware side of noise sources (ring oscillators, health tests, conditioning circuits) is the subject of the chapter on [true random number generators](/true-random-number-generators). Here the questions are how much noise is enough, how generators combine and protect it, and what happens when they get it wrong.

## Min-entropy and how much seed is enough {#min-entropy}

The unpredictability of a seed is measured from the attacker's side. An attacker who wants to guess a value $X$ tries the most likely value first, so the quantity that matters is the probability of that best guess.

> [!DEFINITION] Min-entropy
> $$H_\infty(X) = -\log_2 \max_x \Pr[X = x].$$
> A source with min-entropy $k$ gives the attacker's single best guess a success probability of $2^{-k}$.

Shannon entropy, the average surprise $-\sum_x \Pr[X=x] \log_2 \Pr[X=x]$, can be large while the best guess is still very likely. Take a sensor that reads 0 half of the time and otherwise one of $2^{16}$ other values, all equally likely. Its Shannon entropy is 9 bits, because the rare values are very surprising. Its min-entropy is 1 bit, because an attacker who always guesses 0 is right half of the time. A generator seeded from 128 such readings has 1152 bits of Shannon entropy but only 128 bits of min-entropy, and the second number is the one that tells you how hard the seed is to guess.

Raw samples are biased, so a **conditioning** step compresses them into a shorter, nearly uniform string. In theory the conditioner is a function chosen at random from a universal hash family; in practice it is a cryptographic hash or a block-cipher MAC. The leftover hash lemma says how much compression is needed.

> [!THEOREM] Leftover hash lemma (the form used for seeding)
> If $X$ has min-entropy $k$ and $h$ is drawn at random from a universal family of hash functions with $m$-bit output, then $(h, h(X))$ is within statistical distance $2^{-(k-m)/2}$ of $(h, U_m)$, where $U_m$ is uniform on $m$ bits.

For a 128-bit seed extracted from 256 bits of min-entropy the distance is $2^{-64} \approx 5.42 \times 10^{-20}$. From only 160 bits it is $2^{-16} \approx 1.53 \times 10^{-5}$, which is far too large for a key. The lemma is the reason to gather well over $m$ bits of min-entropy before extracting $m$. A common engineering rule of thumb is to collect 256 bits for a generator aimed at 128-bit security. The rule comes from practitioners rather than from a standard: NIST SP 800-90A asks that the entropy input at instantiation carry at least the generator's security strength, so 128 bits for a 128-bit generator. How to build an entropy source, estimate its min-entropy and test it continuously is the subject of NIST SP 800-90B, published in January 2018.

<details><summary>Full program: Shannon entropy against min-entropy, and the lemma's bound</summary>

```python title="min_entropy.py"
# Shannon entropy against min-entropy for a skewed noise source, and the
# leftover hash lemma bound for squeezing 128 bits out of a seed.
from math import log2

# one sample: the value 0 half the time, otherwise one of 2**16 other values
probs = [1 / 2] + [2 ** -17] * 2 ** 16
shannon = -sum(p * log2(p) for p in probs)
min_entropy = -log2(max(probs))
print(f"Shannon entropy {shannon:.1f} bits, min-entropy {min_entropy:.1f} bits")
print(f"the best single guess is right with probability {max(probs)}")
n = 128
print(f"{n} samples: Shannon {n * shannon:.0f} bits, min-entropy {n * min_entropy:.0f} bits")
m = 128                            # output bits wanted from the extractor
for k in (256, 160):               # min-entropy collected
    print(f"k = {k}, m = {m}: distance at most 2^-{(k - m) // 2} = {2.0 ** (-(k - m) / 2):.3g}")
```

```text id="min-entropy-out"
Shannon entropy 9.0 bits, min-entropy 1.0 bits
the best single guess is right with probability 0.5
128 samples: Shannon 1152 bits, min-entropy 128 bits
k = 256, m = 128: distance at most 2^-64 = 5.42e-20
k = 160, m = 128: distance at most 2^-16 = 1.53e-05
```

</details>

<Quiz id="q1" />

## Hardware noise sources {#hardware-sources}

Most processors now carry a noise source of their own. Intel's digital random number generator samples thermal noise, conditions it with AES-CBC-MAC and feeds a deterministic generator. Two instructions read it. **RDRAND** returns output of that deterministic generator, which the hardware reseeds continually. **RDSEED** returns seed-grade output meant for seeding other generators. RDSEED output is still conditioned, and the design follows NIST SP 800-90B and SP 800-90C. Neither instruction exposes raw noise, a point that is often stated the wrong way round.

Arm added the optional FEAT_RNG feature in Armv8.5-A. It defines two system registers, read with the `MRS` instruction: **RNDR** returns output of a deterministic generator that is reseeded periodically, and **RNDRRS** returns output that was reseeded from the true source immediately before the read. Because the feature is optional, software has to check an ID register before using it. Hardware security modules and smart cards go further and carry their own analogue noise sources.

Operating systems seldom trust a single source. The kernel mixes the hardware generator's output with the timing of interrupts, disk completions and keyboard or mouse events, hashing everything into an **entropy pool** that seeds its CSPRNG. This is defence in depth: if one source is weak, or even dishonest, the unpredictability of the others survives the hash.

> [!DEEPER] Going deeper: when mixing can fail
> The claim needs two conditions. The mixing function must be a cryptographic hash (XOR alone lets a source cancel what came before it), and the bad source must not see the other inputs before choosing its own. A source that can read the pool and choose its contribution can try many values and keep the one that makes the result land in a set it likes. Kernel designers therefore hash hardware output together with other inputs instead of handing it straight to callers.

## Entropy pools and Fortuna {#fortuna}

Suppose an attacker learns the generator's internal state, perhaps through a memory leak. Until fresh entropy is mixed in, the attacker can compute every output. Reseeding often seems to fix this, but if only a few unknown bits arrive between reseeds, the attacker can try every value of those bits, compare the predictions with outputs they observe, and stay in control indefinitely. Waiting until enough entropy has accumulated would work, but it needs an estimate of the entropy rate, and such estimates are notoriously unreliable.

**Fortuna**, designed by Niels Ferguson and Bruce Schneier in 2003, removes the need for an estimate. Incoming events are spread in turn over 32 pools. At the $r$-th reseed, pool $i$ is included exactly when $2^i$ divides $r$: pool 0 at every reseed, pool 1 at every second one, pool 2 at every fourth one, and pool $i$ at every $2^i$-th one. A pool that is used rarely has collected events for a long time, so whatever the true rate, some pool eventually brings enough new entropy to lock the attacker out.

![A grid with eight rows for reseeds 1 to 8 and four columns for pools 0 to 3. Filled cells mark the pools used: pool 0 in every row; pool 1 in rows 2, 4, 6 and 8; pool 2 in rows 4 and 8; pool 3 in row 8 only. A label under the grid says that pool i is used at every (2 to the power i)-th reseed.](figures/fortuna-pools.svg)

*Figure 2. Fortuna's reseed schedule for the first eight reseeds and the first four pools.*

The program below models a stolen state. Fresh events supply a fixed number of unknown bits per reseed interval, spread evenly over the pools, and the attacker is locked out once a single reseed brings in at least 128 unknown bits. A design with one pool that reseeds at every interval recovers only if each interval alone brings 128 bits.

```python title="fortuna.py"
# Fortuna's reseed schedule and how fast it recovers from a stolen state (a toy model).
POOLS, NEED = 32, 128              # an attacker who must guess 128 new bits is locked out


def pools_used(r):                 # pool i joins reseed r when 2**i divides r
    return [i for i in range(POOLS) if r % 2 ** i == 0]


def recovery(bits_per_interval):   # reseeds until the attacker is locked out
    rate, unknown = bits_per_interval / POOLS, [0.0] * POOLS
    for r in range(1, 2 ** 20):    # the state was stolen just after reseed 0
        unknown = [u + rate for u in unknown]       # new events, spread over the pools
        if sum(unknown[i] for i in pools_used(r)) >= NEED:
            return r
        for i in pools_used(r):    # too few new bits: the attacker guesses them
            unknown[i] = 0.0


for r in range(1, 9):
    print(f"reseed {r}: pools {pools_used(r)}")
for b in (128, 32, 8, 1):
    one_pool = "1" if b >= NEED else "never"
    print(f"{b:3} new bits per interval: one pool {one_pool:>5}, Fortuna {recovery(b)}")
```

```text id="fortuna-out"
reseed 1: pools [0]
reseed 2: pools [0, 1]
reseed 3: pools [0]
reseed 4: pools [0, 1, 2]
reseed 5: pools [0]
reseed 6: pools [0, 1]
reseed 7: pools [0]
reseed 8: pools [0, 1, 2, 3]
128 new bits per interval: one pool     1, Fortuna 32
 32 new bits per interval: one pool never, Fortuna 128
  8 new bits per interval: one pool never, Fortuna 512
  1 new bits per interval: one pool never, Fortuna 4096
```

With 8 unknown bits per interval, each pool gains a quarter of a bit per interval. Pools 0 to 9 are used together at reseed 512, carrying $\tfrac14(1 + 2 + \dots + 512) = 255.75$ unknown bits, while at reseed 256 pools 0 to 8 carry only 127.75. The single pool never recovers at this rate, and Fortuna does without knowing the rate at all. The price shows in the line for 128 bits: when entropy is plentiful, Fortuna takes longer than the simple design. Recovery time grows in proportion to the inverse of the rate, which is the bounded behaviour the design guarantees.

Fortuna is in wide use. FreeBSD's `/dev/random` has used it by default since FreeBSD 11.0, and the older Yarrow generator was removed in 12.0. Apple's platform security guide describes the kernel generator of macOS and iOS as derived from Fortuna, with a 256-bit security target.

<Quiz id="q2" />

## ChaCha20 generators and backtracking resistance {#chacha-generators}

The generator behind the pool is usually a stream cipher. Linux has used [ChaCha20](/chacha20) for its kernel generator since version 4.8 in 2016. Later releases changed the pool: version 5.17 replaced SHA-1 with BLAKE2s for extracting entropy, and version 5.18 made `/dev/random` and `/dev/urandom` the same device on most architectures. OpenBSD's `arc4random` has used ChaCha20 since OpenBSD 5.5 in 2014, replacing the [RC4](/lfsrs-rc4-and-stream-cipher-security#rc4-attacks) that gave the function its name. ChaCha20 suits the job because it is fast in software and uses no lookup tables. It was published in 2008 and has been studied extensively since then without a practical break.

> [!DEFINITION] Backtracking resistance
> A generator is backtracking resistant if an attacker who learns its state at time $t$ still cannot compute the outputs it produced before $t$.

The generator introduced in version 4.8 gets this property by refreshing its key after each request. It produces one extra block of keystream, overwrites its own key with part of it, and returns the rest; the old key, the only thing that could regenerate earlier output, no longer exists anywhere. The reverse direction, recovering after a compromise, needs new entropy, and that is the job of reseeding. The program shows both: a thief who copies the state predicts the next read, and loses track after one reseed with input they did not see.

<details><summary>Full program: a ChaCha20 generator with fast key erasure</summary>

```python title="chacha_rng.py"
# A ChaCha20 generator with fast key erasure, for learning only: after every request
# it overwrites its own key, so a later state theft cannot rebuild earlier output.
# Real systems call the operating system's generator (os.urandom, getrandom).
import hashlib
import struct

M = 0xFFFF_FFFF


def quarter(s, a, b, c, d):
    for x, y, z, r in ((a, b, d, 16), (c, d, b, 12), (a, b, d, 8), (c, d, b, 7)):
        s[x] = (s[x] + s[y]) & M
        s[z] ^= s[x]
        s[z] = ((s[z] << r) | (s[z] >> (32 - r))) & M


def chacha20_block(key, counter, nonce):          # RFC 8439, Section 2.3
    init = list(struct.unpack("<16I", b"expand 32-byte k" + key + struct.pack("<I", counter) + nonce))
    s = init[:]
    for _ in range(10):                          # 20 rounds: column, then diagonal
        for q in ((0, 4, 8, 12), (1, 5, 9, 13), (2, 6, 10, 14), (3, 7, 11, 15),
                  (0, 5, 10, 15), (1, 6, 11, 12), (2, 7, 8, 13), (3, 4, 9, 14)):
            quarter(s, *q)
    return struct.pack("<16I", *((x + y) & M for x, y in zip(s, init)))


class Generator:
    def __init__(self, seed):                    # seed: 32 bytes from an entropy pool
        self.key = seed

    def read(self, n):                           # n <= 32 bytes per request in this toy
        block = chacha20_block(self.key, 0, bytes(12))
        self.key = block[:32]                    # new key first: the old one is gone
        return block[32:32 + n]

    def reseed(self, fresh):                     # mix new entropy in with BLAKE2s
        self.key = hashlib.blake2s(self.key + fresh).digest()


# RFC 8439 test vector (Section 2.3.2): key 00..1f, counter 1, nonce 00000009 0000004a 00000000
vec = chacha20_block(bytes(range(32)), 1, bytes.fromhex("000000090000004a00000000"))
print("RFC 8439 block ok:", vec[:16].hex() == "10f1e7e4d13b5915500fdd1fa32071c4")
g = Generator(bytes(32))                         # a fixed seed keeps the run repeatable
first = g.read(16)
thief = Generator(g.key)                         # an attacker copies the state here
print("thief predicts the next read:", thief.read(16) == g.read(16))
g.reseed(b"interrupt timings the thief never saw")
print("thief predicts after a reseed:", thief.read(16) == g.read(16))
print("state still holds the seed key:", g.key == bytes(32))
```

```text id="chacha-rng-out"
RFC 8439 block ok: True
thief predicts the next read: True
thief predicts after a reseed: False
state still holds the seed key: False
```

</details>

## Asking the operating system for random bytes {#platform-apis}

Every major platform exposes its kernel generator through a system call or a device, and that is where application code should get its random bytes.

| Platform | Interface | Behaviour |
|---|---|---|
| Linux | `getrandom()` | blocks at boot until the generator is seeded, never afterwards |
| Linux | `/dev/urandom` | never blocks; safe once the generator is seeded |
| macOS, iOS | `/dev/urandom` | reads the Fortuna-based kernel generator |
| Windows | `BCryptGenRandom()` | reads the system generator |
| Python | `os.urandom()` | wraps the operating system's call |
| Python | `secrets` | tokens, passwords and keys, built on the same source |

All of these draw from the kernel CSPRNG. The one difference that matters is early boot. A freshly flashed embedded device, with no disk, no keyboard and an idle network, may read `/dev/urandom` before its pool holds any real entropy, and thousands of identical devices then generate identical or related keys. Heninger and colleagues found exactly this in 2012 when they scanned the internet for weak RSA and DSA keys. `getrandom()` waits until the generator is seeded, which is why it is the right call. Since version 5.18 the kernel also tries to finish seeding when `/dev/urandom` is read early, but on architectures without a cycle counter it still cannot, and the read returns without waiting. Python's `os.urandom` uses `getrandom()` in blocking mode on Linux, and the `secrets` module, added in version 3.6 of Python, wraps it for tokens and passwords.

<Quiz id="q3" />

## The Mersenne Twister is predictable {#mersenne-twister}

The general-purpose generators in programming languages are a different kind of tool. Python's `random` module uses the Mersenne Twister MT19937, which has excellent statistical quality for simulations and no security at all. Its state is 624 words of 32 bits. Each output is one state word passed through a **tempering** map of shifts, masks and XORs, and that map is invertible. An attacker who sees 624 consecutive 32-bit outputs inverts the tempering, holds the whole state, and computes every later output.

```python title="mt_clone.py"
# Rebuild Python's Mersenne Twister from 624 outputs and predict what follows.
# For learning only: keys, nonces and tokens come from the secrets module.
import random


def undo(y, shift, mask):            # invert y ^= (y << shift) & mask, or >> for shift < 0
    x = y
    for _ in range(32):
        x = y ^ (((x << shift) if shift > 0 else (x >> -shift)) & mask)
    return x


def untemper(y):                     # the four tempering steps, in reverse order
    y = undo(y, -18, 0xFFFF_FFFF)
    y = undo(y, 15, 0xEFC6_0000)
    y = undo(y, 7, 0x9D2C_5680)
    return undo(y, -11, 0xFFFF_FFFF)


victim = random.Random(2026)         # the victim's generator; its seed is never used below
seen = [victim.getrandbits(32) for _ in range(624)]
clone = random.Random()
clone.setstate((3, tuple(untemper(v) for v in seen) + (624,), None))
print("next 3 from victim:", [victim.getrandbits(32) for _ in range(3)])
print("next 3 from clone :", [clone.getrandbits(32) for _ in range(3)])
print("same 16-byte token:", victim.randbytes(16) == clone.randbytes(16))
```

```text id="mt-out"
next 3 from victim: [1095106304, 3378442704, 634295292]
next 3 from clone : [1095106304, 3378442704, 634295292]
same 16-byte token: True
```

Each `undo` call reverses one tempering step by repeated substitution: the bits that the shift brought in are known first, and each pass recovers more of the word. Seeding the Mersenne Twister from `os.urandom` changes nothing, because the attack never uses the seed. The Python documentation says plainly that `random` must not be used for security. Keys, nonces and session tokens come from `secrets.token_bytes(32)` or `os.urandom(32)`.

<Quiz id="q4" />

## Two failures of seeding: Debian and cloned machines {#seeding-failures}

The best-known seeding failure is [Debian's OpenSSL](/secret-writing-and-the-security-mindset#randomness). In 2006 a Debian-only change, first shipped in package version 0.9.8c-1, removed the lines that mixed entropy into OpenSSL's pool, because the memory-debugging tool Valgrind had warned about them. The process ID was left as the main varying input. Linux process IDs then ran from 1 to 32,767, so every architecture and key type had only $2^{15} - 1 = 32{,}767$ possible keys, and anyone could precompute all of them. Debian disclosed the flaw on 13 May 2008 as CVE-2008-0166.

The damage was wider than the weak keys themselves. A DSA signature needs a fresh secret value $k$, and with $s = k^{-1}(h + x r) \bmod q$ anyone who knows $k$ recovers the private key as

$$x = (s k - h)\, r^{-1} \bmod q .$$

On an affected machine, $k$ came from the broken generator and was one of at most 32,767 values. Debian's advisory therefore treated every DSA key that had ever signed on such a machine as compromised, even a key generated elsewhere on a sound system. Those keys had to be revoked and replaced, along with every SSH and TLS key generated on the affected systems.

Virtual machines create a quieter version of the problem. Restoring a snapshot restores the generator's state, so two machines started from the same snapshot, or one machine restored twice, produce the same "random" bytes until they reseed. Two TLS handshakes or two ECDSA signatures can then share a nonce. The fix is to reseed whenever a virtual machine resumes. Hypervisors expose a virtual-machine generation identifier that changes on every restore, and Linux mixes it into its pool and reseeds when it changes.

<Quiz id="q5" />

## Dual_EC_DRBG: a generator with a trapdoor {#dual-ec}

Dual_EC_DRBG is a CSPRNG built on the NIST curve P-256. It has two public points $P$ and $Q$ and a secret state $s_i$, a number. Each step computes

$$
\begin{aligned}
s_{i+1} &= x(s_i P),\\
r_i &= \mathrm{trunc}\big(x(s_{i+1} Q)\big),
\end{aligned}
$$

where $x(\cdot)$ is the $x$-coordinate of a point and $\mathrm{trunc}$ removes its top 16 bits. The output $r_i$ is 240 bits, or 30 bytes. Recovering $s_{i+1}$ from $x(s_{i+1} Q)$ is an elliptic-curve discrete logarithm, so for someone who knows only $P$ and $Q$ the generator looks sound.

Now suppose someone knows a number $d$ with $P = dQ$. From an output $r_i$ they try all $2^{16}$ values of the missing top bits. Each value that is a valid $x$-coordinate gives a point $R$ that might be $s_{i+1}Q$, and

$$d R = d\, s_{i+1} Q = s_{i+1} (dQ) = s_{i+1} P,$$

so $x(dR)$ is the generator's next state $s_{i+2}$. The candidate that predicts the next output correctly is the real one. After that, every future output is known. Dan Shumow and Niels Ferguson pointed this out in 2007: whoever generated $P$ and $Q$ could have kept such a $d$, and nothing in the standard proved otherwise.

![Two boxes at the top: state s, and an arrow labelled times P to next state x(sP). From state s an arrow labelled times Q leads down to the point sQ, then an arrow labelled x-coordinate to a box that drops the top 16 bits, then to the output r, 240 bits or 30 bytes. A dashed red path runs from the output to a box that tries 65,536 fillings to get the point R = sQ, up to a box that multiplies by d and gives x(dR) = x(sP), and up to the next-state box. A legend says the solid path is the generator with public P and Q, and the dashed path is the trapdoor, which needs d with P = dQ.](figures/dual-ec.svg)

*Figure 3. Dual EC's state update and output (solid), and the trapdoor path from one output to the next state (dashed).*

The toy below runs Dual EC on a curve over a 16-bit prime, $y^2 = x^3 - 3x + 26$ modulo 65,479, whose group has 65,731 points, a prime number. Each output drops the top 4 of 16 bits, so the attacker tries 16 values where the real attack tries 65,536.

```python id="dual-ec-core"
def generate(s, count):                       # the generator: outputs and final state
    out = []
    for _ in range(count):
        s = mul(s, P)[0]                      # s_{i+1} = x(s_i P)
        out.append(mul(s, Q)[0] & MASK)       # output x(s_{i+1} Q), truncated
    return out, s


outputs, _ = generate(12345, 6)               # a secret seed, six 12-bit outputs
seen = outputs[:2]                            # the attacker sees the first two
found = []
for top in range(1 << DROP):                  # every value of the dropped bits
    R = lift((top << (16 - DROP)) | seen[0])  # a point s*Q with that x, if any
    if R is None:
        continue
    s_next = mul(d, R)[0]                     # x(d*s*Q) = x(s*P): the next state
    if mul(s_next, Q)[0] & MASK == seen[1]:   # does it explain the second output?
        found.append(s_next)
predicted, _ = generate(found[0], 4)
print("outputs        :", outputs)
print("states kept    :", len(found))
print("predicted      :", predicted)
print("prediction ok  :", predicted == outputs[2:])
```

```text id="dual-ec-out"
outputs        : [176, 3828, 880, 2152, 3634, 1614]
states kept    : 1
predicted      : [880, 2152, 3634, 1614]
prediction ok  : True
```

From two outputs the attacker keeps exactly one candidate state and predicts the remaining four outputs.

<details><summary>Full program: Dual EC on a toy curve, with the trapdoor</summary>

```python title="dual_ec_toy.py"
# Dual EC on a toy curve, for learning only: whoever knows d with P = d*Q
# turns one output into the generator's next state. Real systems use a vetted library.
p, a, b = 65479, -3, 26                       # y^2 = x^3 - 3x + 26 mod p, 65731 points


def add(A, B):                                # elliptic-curve point addition
    if A is None or B is None:
        return A or B
    (x1, y1), (x2, y2) = A, B
    if x1 == x2 and (y1 + y2) % p == 0:
        return None
    m = (3 * x1 * x1 + a) * pow(2 * y1, -1, p) if A == B else (y2 - y1) * pow(x2 - x1, -1, p)
    x3 = (m * m - x1 - x2) % p
    return x3, (m * (x1 - x3) - y1) % p


def mul(k, A):                                # k*A by double-and-add
    R = None
    while k:
        R, A, k = (add(R, A) if k & 1 else R), add(A, A), k >> 1
    return R


def lift(x):                                  # a point with this x, or None
    if x >= p:
        return None
    r = (x ** 3 + a * x + b) % p
    y = pow(r, (p + 1) // 4, p)               # square root, since p = 3 mod 4
    return (x, y) if y * y % p == r else None


Q = lift(3)
d = 4321                                      # the trapdoor
P = mul(d, Q)                                 # published as if it were arbitrary
DROP = 4                                      # output drops the top 4 of 16 bits
MASK = (1 << (16 - DROP)) - 1


def generate(s, count):                       # the generator: outputs and final state
    out = []
    for _ in range(count):
        s = mul(s, P)[0]                      # s_{i+1} = x(s_i P)
        out.append(mul(s, Q)[0] & MASK)       # output x(s_{i+1} Q), truncated
    return out, s


outputs, _ = generate(12345, 6)               # a secret seed, six 12-bit outputs
seen = outputs[:2]                            # the attacker sees the first two
found = []
for top in range(1 << DROP):                  # every value of the dropped bits
    R = lift((top << (16 - DROP)) | seen[0])  # a point s*Q with that x, if any
    if R is None:
        continue
    s_next = mul(d, R)[0]                     # x(d*s*Q) = x(s*P): the next state
    if mul(s_next, Q)[0] & MASK == seen[1]:   # does it explain the second output?
        found.append(s_next)
predicted, _ = generate(found[0], 4)
print("outputs        :", outputs)
print("states kept    :", len(found))
print("predicted      :", predicted)
print("prediction ok  :", predicted == outputs[2:])
```

</details>

<Quiz id="q6" />

## How Dual EC was standardised and withdrawn {#dual-ec-history}

NIST standardised Dual_EC_DRBG in SP 800-90 in June 2006, alongside three generators built from hashes, HMAC and block ciphers, and kept it when the document became SP 800-90A in January 2012. Shumow and Ferguson's warning came in a short talk at CRYPTO 2007, and the points in the standard came with no explanation of how they had been chosen. The NSA was widely believed to have chosen them.

Two events turned suspicion into action. Documents leaked by Edward Snowden in 2013 described an NSA effort to influence standards, and on 20 December 2013 Reuters reported that RSA Security had made Dual EC the default generator of its BSAFE library under a 2004 contract with the NSA worth $10 million. RSA denied knowing of a back door. In 2014 Checkoway and colleagues measured how practical the attack was against real TLS implementations, using points they generated themselves so that they knew $d$. Their USENIX Security paper showed that the attack worked against several real TLS libraries, and that its cost depended on how much raw generator output each library sent in the clear. NIST advised against Dual EC in April 2014, removed it from the draft of SP 800-90A Revision 1, and published the final revision in June 2015.

The lessons have shaped standards since. Constants should come from a transparent process that anyone can rerun, the "nothing-up-my-sleeve" idea discussed for [curve constants](/standard-curves-and-key-sizes#seeds). A design that is much slower than its alternatives, as Dual EC was, needs a reason to exist. And a public warning should not take about seven years to act on, as it did between 2007 and 2014.

## Why cryptographic libraries matter {#libraries}

Few programmers implement a primitive themselves, and few cryptographic failures in the field are failures of the mathematics. Most happen at the interface between a library and the code that calls it: a missing length check inside the library, or a caller who reuses a nonce, skips a tag check or picks the wrong mode. Four libraries cover most of the landscape.

- **OpenSSL** is the most widely deployed. It has an enormous feature set and a low-level C interface that is easy to misuse, and it was the home of Heartbleed.
- **BoringSSL** is Google's fork of OpenSSL with legacy code removed. It runs in Chrome, Android and Google's servers, and its maintainers say it is not intended for general use and promise no stable API.
- **libsodium** derives from NaCl, the library Bernstein, Lange and Schwabe described in 2012. It is high-level and opinionated: `crypto_box()` does public-key authenticated encryption with X25519 key agreement, the XSalsa20 stream cipher and the Poly1305 authenticator, and `crypto_sign()` makes signatures. Its documentation now notes that `crypto_box` is not post-quantum.
- **Go's crypto packages** put correctness first, with audited constant-time code and a clean interface.

| Library | Language | API level | FIPS 140-3 | Misuse risk |
|---|---|---|---|---|
| OpenSSL | C | low | FIPS provider | high |
| BoringSSL | C | low to middle | partial (a separate module) | medium |
| libsodium | C | high | none | low |
| Go crypto | Go | middle | own validated module | low |
| Python `cryptography` | Python and C | middle to high | through OpenSSL | low |

Go's own cryptographic module received a FIPS 140-3 validation in 2026. All FIPS 140-2 validations moved to the historical list in September 2026, so only 140-3 validations remain active.

<Quiz id="q7" />

## Heartbleed and the funding of critical code {#heartbleed}

[Heartbleed](/tls-in-practice-and-historical-attacks#heartbleed), CVE-2014-0160, was a missing bounds check in OpenSSL's TLS heartbeat code: a request claimed a payload length and the server copied that many bytes back, reading up to 64 KB of its memory per request, as often as the attacker liked. Private keys, session cookies and passwords leaked. The bug entered the code in December 2011, shipped in a release on 14 March 2012 and was fixed in version 1.0.1g on 7 April 2014, so it was live for two years. Netcraft found the heartbeat extension enabled on 17.5 percent of SSL sites with trusted server certificates, about half a million sites; the measurement study by Durumeric and colleagues estimated that 24 to 55 percent of HTTPS servers in the top million sites were vulnerable at first. A figure of about two-thirds of servers is also often quoted, but it is Netcraft's combined share of Apache and nginx, used as a proxy for OpenSSL.

The lasting lesson was about money. Code that secured most of the web was maintained by a handful of mostly unpaid volunteers. The Linux Foundation launched the Core Infrastructure Initiative in April 2014 to fund such projects, and it was folded into the Open Source Security Foundation (OpenSSF) when that launched in August 2020.

## Choosing a library and an API level {#choosing}

Three rules cover most decisions. Use the highest-level interface that does the job: a "seal this message" call such as Fernet or `crypto_box` before a raw block cipher. Prefer opinionated libraries, whose designers have already chosen the algorithms, nonce handling and encodings. And subscribe to the library's security advisories and patch promptly, since a vetted library with a known bug is only as safe as its oldest deployment.

Python's standard library offers `hashlib` (SHA-256, SHA-3, BLAKE2) for hashing only, and `secrets` for random tokens and passwords. Encryption comes from the third-party `cryptography` package, which uses OpenSSL underneath and has two layers. The upper layer offers **Fernet**, authenticated symmetric encryption with key rotation through `MultiFernet` and an optional maximum token age (`ttl`) on decryption. The lower layer is called `hazmat`, short for hazardous materials, and the library chose that name as a warning. It exposes AES-GCM, ChaCha20-Poly1305, RSA, ECDSA, X25519, HKDF and the rest, with no protection against using them wrongly.

## Fernet and AESGCM: two levels of one library {#fernet-vs-aesgcm}

The difference between the levels shows in who is responsible for the nonce.

> [!DEFINITION] Fernet token
> A Fernet key is 32 bytes: a 128-bit signing key followed by a 128-bit encryption key. A token is the byte 0x80 (the version), a 64-bit timestamp, a random 128-bit IV, the AES-128-CBC ciphertext of the padded message, and an HMAC-SHA256 tag over all the preceding fields, encoded in URL-safe base64.

The caller of Fernet supplies a key and a message and nothing else. The library picks the IV, always computes the tag, and on decryption compares the tag in constant time before it decrypts anything. A five-byte message pads to one 16-byte block, so its token is $1 + 8 + 16 + 16 + 32 = 73$ bytes, which base64 turns into 100 characters. The program below rebuilds Fernet from its specification and reproduces the specification's own test token.

The Fernet program needs a small AES-128 module, listed first; save it beside the Fernet program under the file name shown above its code.

<details><summary>Full program: AES-128 for the Fernet program</summary>

```python title="aes128.py"
# AES-128 encryption of one block, written from FIPS 197 for teaching (encryption only).
# The S-box is computed: the inverse in GF(2^8) followed by the affine map.


def xtime(a):
    return ((a << 1) ^ 0x1B) & 0xFF if a & 0x80 else a << 1


def gmul(a, b):
    r = 0
    while b:
        r, a, b = (r ^ a if b & 1 else r), xtime(a), b >> 1
    return r


def _sbox(x):
    inv = next((y for y in range(1, 256) if gmul(x, y) == 1), 0)
    rot = lambda v, n: ((v << n) | (v >> (8 - n))) & 0xFF
    return inv ^ rot(inv, 1) ^ rot(inv, 2) ^ rot(inv, 3) ^ rot(inv, 4) ^ 0x63


SBOX = [_sbox(x) for x in range(256)]


def expand_key(key):                     # 11 round keys of 16 bytes
    w, rcon = [list(key[i:i + 4]) for i in range(0, 16, 4)], 1
    for i in range(4, 44):
        t = w[i - 1][:]
        if i % 4 == 0:
            t = [SBOX[b] for b in t[1:] + t[:1]]
            t[0] ^= rcon
            rcon = xtime(rcon)
        w.append([x ^ y for x, y in zip(w[i - 4], t)])
    return [sum(w[4 * r:4 * r + 4], []) for r in range(11)]


def encrypt_block(round_keys, block):
    s = [b ^ k for b, k in zip(block, round_keys[0])]
    for r in range(1, 11):
        s = [SBOX[b] for b in s]
        s = [s[(i + 4 * (i % 4)) % 16] for i in range(16)]           # ShiftRows
        if r < 10:                                                    # MixColumns
            s = sum(([gmul(c[0], 2) ^ gmul(c[1], 3) ^ c[2] ^ c[3],
                      c[0] ^ gmul(c[1], 2) ^ gmul(c[2], 3) ^ c[3],
                      c[0] ^ c[1] ^ gmul(c[2], 2) ^ gmul(c[3], 3),
                      gmul(c[0], 3) ^ c[1] ^ c[2] ^ gmul(c[3], 2)]
                     for c in (s[i:i + 4] for i in range(0, 16, 4))), [])
        s = [b ^ k for b, k in zip(s, round_keys[r])]
    return bytes(s)


if __name__ == "__main__":               # FIPS 197, Appendix C.1
    out = encrypt_block(expand_key(bytes(range(16))), bytes.fromhex("00112233445566778899aabbccddeeff"))
    print(out.hex() == "69c4e0d86a7b0430d8cdb78070b4c55a")
```

```text id="aes128-out"
True
```

</details>

<details><summary>Full program: Fernet from its specification, with a tampered token</summary>

```python title="fernet_toy.py"
# Fernet from its specification, for learning only (real code uses a vetted library).
# AES-128 comes from aes128.py, written from FIPS 197; HMAC and SHA-256 from the standard library.
import base64
import hashlib
import hmac
import struct
from aes128 import encrypt_block, expand_key


def fernet_encrypt(key, plaintext, now, iv):
    sign_key, enc_key = key[:16], key[16:]           # one 32-byte key, two halves
    pad = 16 - len(plaintext) % 16                    # PKCS #7 padding
    data, prev, ct, rk = plaintext + bytes([pad]) * pad, iv, b"", expand_key(enc_key)
    for i in range(0, len(data), 16):                 # AES-128-CBC
        prev = encrypt_block(rk, bytes(x ^ y for x, y in zip(data[i:i + 16], prev)))
        ct += prev
    body = b"\x80" + struct.pack(">Q", now) + iv + ct    # version, time, IV, ciphertext
    tag = hmac.new(sign_key, body, hashlib.sha256).digest()
    return base64.urlsafe_b64encode(body + tag)


def fernet_check(key, token):                         # the tag is checked before anything else
    raw = base64.urlsafe_b64decode(token)
    good = hmac.new(key[:16], raw[:-32], hashlib.sha256).digest()
    if raw[0] != 0x80 or not hmac.compare_digest(good, raw[-32:]):
        raise ValueError("invalid token")             # fatal: never decrypt, never retry
    return struct.unpack(">Q", raw[1:9])[0]           # the timestamp, for the ttl check


# The test vector of the Fernet specification (generate.json)
key = base64.urlsafe_b64decode("cw_0x689RpI-jtRR7oE8h_eQsKImvJapLeSbXpwF4e4=")
want = b"gAAAAAAdwJ6wAAECAwQFBgcICQoLDA0ODy021cpGVWKZ_eEwCGM4BLLF_5CV9dOPmrhuVUPgJobwOz7JcbmrR64jVmpU4IwqDA=="
token = fernet_encrypt(key, b"hello", 499162800, bytes(range(16)))
print("matches the spec vector:", token == want)
print("token bytes:", len(base64.urlsafe_b64decode(token)), " characters:", len(token))
print("timestamp:", fernet_check(key, token))
raw = bytearray(base64.urlsafe_b64decode(token))
raw[30] ^= 1                                          # flip one ciphertext bit
try:
    fernet_check(key, base64.urlsafe_b64encode(raw))
except ValueError as e:
    print("tampered token:", e)
```

```text id="fernet-out"
matches the spec vector: True
token bytes: 73  characters: 100
timestamp: 499162800
tampered token: invalid token
```

</details>

The `hazmat` class `AESGCM` asks for more. Its caller passes a 12-byte nonce, typically `os.urandom(12)`, on every call and must guarantee that no nonce ever repeats under one key. In return the caller gets associated data, a choice of algorithm and better speed. Every extra parameter is a decision the caller can get wrong, and the next section lists the ones that are got wrong most often.

## Six common misuses {#misuse}

| Misuse | What goes wrong | Fix |
|---|---|---|
| Nonce reuse: a counter that wraps or resets, a coarse timestamp, a fixed nonce | keystream reuse; for GCM, forgeries | random nonces where the nonce space is large enough, or a counter stored durably |
| ECB mode | equal plaintext blocks give equal ciphertext blocks | an AEAD such as AES-GCM or ChaCha20-Poly1305 |
| CBC or CTR without a MAC | bit flipping and padding oracles | an AEAD |
| A key that is a plain hash of a password | fast offline guessing | Argon2, scrypt or PBKDF2 with proper parameters |
| `random.random()` for keys or nonces | the generator's state can be rebuilt | `os.urandom()` or `secrets` |
| Catching a failed decryption and carrying on | the attacker gets an oracle, or forged data is used | treat an authentication failure as fatal |

Each row has its own chapter: [ECB](/ecb-cbc-and-classical-modes#ecb), [malleable modes](/counter-mode-and-malleability#ctr-malleability), the [padding oracle](/ecb-cbc-and-classical-modes#padding-oracle), [password hashing](/password-hashing-and-kdfs#stretching) and the [Mersenne Twister](#mersenne-twister) above. Two rows deserve a comment. Random 96-bit nonces are safe only while the number of messages per key stays well below the birthday bound, which is why NIST limits GCM with random IVs to $2^{32}$ messages per key; a counter must survive restarts and crashes, or it repeats values after a reboot. And exceptions such as `InvalidTag` or Fernet's `InvalidToken` exist so that the program stops: code that logs them and uses the data anyway has thrown the tag away.

## Nonce reuse in GCM, and how far the damage reaches {#gcm-nonce-reuse}

When two messages are encrypted under the same key and nonce, any stream cipher or counter-mode cipher uses the same keystream twice, and it cancels: $c_1 \oplus c_2 = m_1 \oplus m_2$. An attacker who knows or guesses part of one message reads the same positions of the other. Sliding a likely word along $c_1 \oplus c_2$ and looking for readable text is called **crib dragging**.

![Two panels, one above the other. The upper panel, unique nonces, shows keystream(N1) and keystream(N2) in separate boxes, each XORed with its own message m1 or m2 to give c1 or c2, with the note that c1 and c2 are unrelated. The lower panel, reused nonce, shows one box keystream(N) feeding both XORs, with m1 and m2 coming in from the sides and c1 and c2 below; the caption line reads c1 XOR c2 = m1 XOR m2, the keystream cancels.](figures/nonce-reuse.svg)

*Figure 4. Unique nonces give independent keystreams; a reused nonce lets the keystream cancel.*

```python title="nonce_reuse.py"
# Two messages under one key and one nonce: the keystream cancels. For learning only;
# the toy cipher is HMAC-SHA-256 in counter mode, and real code uses a vetted AEAD.
import hashlib
import hmac


def keystream(key, nonce, n):
    blocks = (hmac.new(key, nonce + i.to_bytes(4, "big"), hashlib.sha256).digest()
              for i in range((n + 31) // 32))
    return b"".join(blocks)[:n]


def xor(a, b):
    return bytes(x ^ y for x, y in zip(a, b))


key, nonce = b"k" * 32, b"fixed-nonce!"           # the bug: the same nonce twice
m1, m2 = b"meet me at the north gate at ten", b"the vault code is 4177; burn it."
c1, c2 = (xor(m, keystream(key, nonce, len(m))) for m in (m1, m2))
x = xor(c1, c2)                                   # the attacker computes this
print("c1 xor c2 == m1 xor m2:", x == xor(m1, m2))
for pos in range(len(x) - 3):                     # drag the guess "the " along
    piece = xor(x[pos:pos + 4], b"the ")
    if piece.replace(b" ", b"").isalpha():
        print(f"offset {pos:2}: the other message has {piece!r}")
print("knowing m1 gives all of m2:", xor(x, m1))
```

```text id="nonce-reuse-out"
c1 xor c2 == m1 xor m2: True
offset  0: the other message has b'meet'
offset 11: the other message has b'ode '
offset 14: the other message has b'toyr'
knowing m1 gives all of m2: b'the vault code is 4177; burn it.'
```

Two of the three hits are real ("meet" from the first message where the second starts with "the ", and "ode " from the second where the first has "the ") and one is noise, which is typical: the attacker extends the real hits with more guesses.

GCM adds a second loss. Its tag is $T = \mathrm{GHASH}_H(A, C) \oplus \mathrm{AES}_K(J_0)$, with hash key $H = \mathrm{AES}_K(0^{128})$ and a mask $\mathrm{AES}_K(J_0)$ derived from the nonce. Two tags under the same nonce share the mask, so their XOR is a polynomial in $H$ with known coefficients, and its roots include $H$. Antoine Joux described this "forbidden attack" in 2006, and an [earlier chapter](/aes-gcm-and-chacha20-poly1305#gcm-nonce-reuse) works it through.

It is easy to overstate what follows. Confidentiality is lost for the messages that shared the nonce. Knowing $H$ alone does not let the attacker forge under any nonce, because a forgery under nonce $N$ also needs the mask for $N$. The attacker gets that mask from any valid ciphertext and tag under $N$, by subtracting the GHASH they can now compute. So forgeries become possible under every nonce for which the attacker has seen one valid message, the repeated nonce included, while a fresh nonce never used before stays safe. For an attacker on the network path, who sees each message before the receiver does, that is nearly every message. Böck and colleagues found 184 HTTPS servers repeating GCM nonces in 2016 and showed that they could inject content into their pages.

<Quiz id="q8" />

## A last exercise: a fleet that boots from one image {#last-exercise}

A company ships 10,000 identical sensors. Each one boots from the same firmware image, reads `/dev/urandom` within a second of power-on to create its TLS key, and encrypts telemetry with AES-GCM using a 96-bit nonce made of a 64-bit counter kept in RAM followed by 32 zero bits. Find the two flaws and fix them.

> [!SOLUTION] Show solution
> 1. **The keys.** At first boot the sensors have no disk history, no user input and almost identical interrupt timing, so the kernel pool may not be seeded when `/dev/urandom` is read. Identical inputs give identical or closely related keys across the fleet. The fix is to use `getrandom()`, which waits until the pool is seeded, to delay key generation until the hardware generator has contributed (or to inject a per-device seed at manufacture), and to check the key against those of other devices at the factory.
> 2. **The nonces.** A counter kept in RAM starts again from 0 after every reboot, so the first messages after each power cycle reuse the nonces of the previous session under the same key. That leaks $m_1 \oplus m_2$ for those messages and the GHASH key $H$, and with it forgeries under every nonce whose message the attacker has seen. The fix is to store the counter durably, writing a reserved range ahead before using it, or to derive a fresh session key at each boot so that a reset counter never meets an old key.
> 3. **What to keep.** AES-GCM itself is fine. Both flaws sit at the boundary between the device and its cryptography, which is where this chapter has found almost every failure.

The [next chapter](/key-management-and-an-engineering-checklist) follows the keys these generators produce: how they are stored, rotated, wrapped and destroyed, and a checklist that gathers the engineering lessons of the series.
