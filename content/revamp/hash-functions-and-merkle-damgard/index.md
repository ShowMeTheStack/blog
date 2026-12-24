---
title: "Hash Functions, the Birthday Attack and Merkle-Damgård"
slug: "hash-functions-and-merkle-damgard"
date: "2026-12-24"
updated: "2026-12-24"
description: "What a cryptographic hash function promises and how the three security properties relate, why every n-bit hash falls to about 2^(n/2) work by the birthday attack, multicollisions and the rho method, and how the Merkle-Damgård construction builds a hash from a compression function, along with the length-extension attack it allows."
tags: [cryptography, hash-functions, collision-resistance, preimage-resistance, birthday-attack, merkle-damgard, length-extension, davies-meyer]
series: "cryptography"
series_order: 25
teaches: [crypto-hash-function-definition, crypto-avalanche-effect, crypto-non-cryptographic-hashes, crypto-collision-resistance, crypto-hash-then-sign-collisions, crypto-chosen-prefix-collision, crypto-hash-families, crypto-preimage-resistance, crypto-second-preimage-resistance, crypto-hash-property-implications, crypto-generic-hash-attack-costs, crypto-birthday-attack, crypto-hash-output-length, crypto-joux-multicollision, crypto-rho-collision-search, crypto-distinguished-points, crypto-merkle-damgard, crypto-md-padding, crypto-md-collision-theorem, crypto-block-cipher-compression-functions, crypto-length-extension-attack, crypto-wide-pipe, crypto-haifa, crypto-chopped-md]
mentions: [crypto-birthday-bound, crypto-hmac, crypto-prf, crypto-euf-cma, crypto-constant-time-compare, sha-256, sha-1, md5, sha-3, crc-32, shattered, blake2]
prerequisites: [probability-for-cryptographers, block-ciphers-and-spn, reduction-proofs, pseudorandomness]
merged_from: []
---

A software vendor publishes an installer together with a 64-character string. Anyone who downloads the installer can recompute the string, and if it matches, the file is the one the vendor released. The same kind of string is what a digital signature signs, what MACs and commitments are built on, and what links the blocks of a blockchain. It is the output of a cryptographic hash function: deterministic and public, yet random-looking, so that inputs differing by one letter give digests that look unrelated.

This chapter states what a hash function must resist, shows the birthday attack that sets the length of every digest together with two refinements (multicollisions and the rho method), and then builds a hash the way MD5, SHA-1 and SHA-2 do, by the Merkle-Damgård construction, whose structure allows length extension. The Python programs are small models written for learning; real systems should use a vetted cryptographic library.

**Prerequisites:** the [birthday bound](/probability-for-cryptographers#birthday), [block ciphers](/block-ciphers-and-spn), and the idea of a [reduction proof](/reduction-proofs).

## What a hash function does {#what-a-hash-does}

A hash function takes a message of any length and returns a string of fixed length $n$, called the **digest** (or hash value, or simply the hash). SHA-256, the most widely used hash today, has $n = 256$: its digest is 256 bits, which is 32 bytes, written as 64 hexadecimal characters.

> [!DEFINITION] Hash function
> A hash function is an efficiently computable map $H : \{0,1\}^* \to \{0,1\}^n$. Its input is a bit string of any length, its output a string of exactly $n$ bits, and computing $H(m)$ takes time polynomial in the length of $m$. A **collision** is a pair of messages $m_1 \ne m_2$ with $H(m_1) = H(m_2)$.

Collisions always exist. The inputs form an infinite set and the outputs a set of $2^n$ strings, so by the pigeonhole principle infinitely many inputs share each digest. Security therefore cannot mean that collisions are absent. It means that no efficient algorithm can *find* one.

![Four inputs of very different sizes, the empty string, the letter a, the word hello and one megabyte of zero bytes, enter a single box labelled H. Out of the box come four digests of identical length, each 256 bits, shown by their first sixteen hexadecimal digits: e3b0c44298fc1c14, ca978112ca1bbdca, 2cf24dba5fb0a30e and d29751f2649b32ff.](figures/hash-box.svg)

*Figure 1. Inputs of any size, digests of one size. Each digest is 256 bits; only the first 16 hex digits are drawn.*

The second thing to see is how the digest reacts to a small change. A good hash shows the **avalanche effect**: flipping one input bit changes each output bit with probability about one half, so about half of the output changes. The next program prints the start of a few SHA-256 digests and compares the digests of `hello` and `hallo`, which differ in one letter.

```python title="avalanche.py"
# SHA-256 digests of a few inputs, and the avalanche effect: a one-letter
# change ("hello" to "hallo") flips about half of the 256 output bits.
import hashlib

for msg in [b"", b"a", b"hello", b"hallo", bytes(10**6)]:
    label = repr(msg) if len(msg) < 10 else "1 MB of zeros"
    print(f"{label:14}", hashlib.sha256(msg).hexdigest()[:16], "...")

d1 = hashlib.sha256(b"hello").digest()
d2 = hashlib.sha256(b"hallo").digest()
flipped = bin(int.from_bytes(d1, "big") ^ int.from_bytes(d2, "big")).count("1")
print("digest size:", len(d1), "bytes =", 8 * len(d1), "bits")
print("bits that differ between hello and hallo:", flipped)

# one bit of input flipped at a time: how many output bits change?
counts = []
for i in range(8 * len(b"hello")):
    m = bytearray(b"hello")
    m[i // 8] ^= 1 << (i % 8)
    d = hashlib.sha256(bytes(m)).digest()
    counts.append(bin(int.from_bytes(d, "big") ^ int.from_bytes(d1, "big")).count("1"))
print("over all 40 one-bit flips: min", min(counts), "max", max(counts),
      "mean", sum(counts) / len(counts))
```

```text output-of="avalanche.py"
b''            e3b0c44298fc1c14 ...
b'a'           ca978112ca1bbdca ...
b'hello'       2cf24dba5fb0a30e ...
b'hallo'       d3751d33f9cd5049 ...
1 MB of zeros  d29751f2649b32ff ...
digest size: 32 bytes = 256 bits
bits that differ between hello and hallo: 128
over all 40 one-bit flips: min 109 max 145 mean 126.4
```

The digests of `hello` and `hallo` differ in 128 of their 256 bits, exactly half. Across all 40 single-bit changes of `hello` the count ranges from 109 to 145 with a mean of 126.4, close to the 128 expected of a random function.

<Quiz id="q1" />

## Keyed and unkeyed, cryptographic and not {#kinds-of-hash}

SHA-256 has no key: anyone can compute it on any input, which is what a download check needs. Where a secret is required, as in a MAC, a construction such as HMAC or a keyed sponge adds a key on top of the hash.

The word "hash" also names a very different kind of function. Hash tables use **non-cryptographic hashes** such as FNV, MurmurHash, CityHash and xxHash, and storage and networks use checksums such as CRC-32 and Adler-32. They are built for speed and for spreading ordinary data evenly, and they offer no collision or preimage resistance. CRC-32 shows how complete that failure is. It is affine over $GF(2)$: if two messages of equal length differ by a bit pattern $\Delta$, their checksums differ by a pattern that depends only on $\Delta$. Choosing four bytes to append is then a system of linear equations in 32 unknown bits, and Gaussian elimination solves it at once. The next program makes a fraudulent payment order carry the checksum of the genuine one.

```python title="crc_forge.py"
# CRC-32 is affine over GF(2): flipping input bits XORs fixed patterns into
# the checksum, so four appended bytes can force any checksum we like.
import zlib


def forge(msg, target):
    base = zlib.crc32(msg + bytes(4))
    basis = {}                       # top bit -> (checksum change, suffix bits)
    for i in range(32):
        v = zlib.crc32(msg + (1 << i).to_bytes(4, "little")) ^ base
        w = 1 << i
        while v and v.bit_length() - 1 in basis:
            bv, bw = basis[v.bit_length() - 1]
            v, w = v ^ bv, w ^ bw
        basis[v.bit_length() - 1] = (v, w)
    v, pick = base ^ target, 0       # Gaussian elimination, solved
    while v:
        bv, bw = basis[v.bit_length() - 1]
        v, pick = v ^ bv, pick ^ bw
    return msg + pick.to_bytes(4, "little")


good = b"pay 100 to alice"
evil = forge(b"pay 999 to mallory", zlib.crc32(good))
print(f"{zlib.crc32(good):08x}", good)
print(f"{zlib.crc32(evil):08x}", evil)
```

```text output-of="crc_forge.py"
c15fbd51 b'pay 100 to alice'
c15fbd51 b'pay 999 to mallory!\xb4e\xa3'
```

A CRC still detects accidental corruption well, which is its job. Where an attacker chooses the data, only a cryptographic hash will do.

## Collision resistance {#collision-resistance}

> [!DEFINITION] Collision resistance
> $H$ is collision resistant if every probabilistic polynomial-time adversary outputs a collision $m_1 \ne m_2$, $H(m_1) = H(m_2)$, with at most negligible probability.

Signatures are the main reason this property matters. A signature scheme signs the digest of a document rather than the document itself, because the digest is short. If an attacker can find two documents $m_1$ and $m_2$ with the same digest, a signature on one is also a valid signature on the other. Suppose $m_1$ is an invoice for 100 dollars of consulting work and $m_2$ transfers ownership of a house. The attacker varies invisible parts of both files (white space, comments, metadata fields in a PDF) until the two share a SHA-1 digest. The victim reads $m_1$ and signs it, and the attacker presents the same signature on $m_2$.

In 2017 Stevens, Bursztein, Karpman, Albertini and Markov published the first collision for the full SHA-1, two different PDF files with the same digest (the SHAttered attack). It was an **identical-prefix** collision: both files start the same, and the attack chooses the colliding blocks that follow. A stronger attack lets the two messages begin differently.

> [!DEFINITION] Chosen-prefix collision
> Given two prefixes $P_1$ and $P_2$ chosen by the attacker, find suffixes $S_1$ and $S_2$ with $H(P_1 \,\|\, S_1) = H(P_2 \,\|\, S_2)$.

This is more dangerous because the prefixes can carry meaning, such as two X.509 certificates for different names and keys. Stevens, Lenstra and de Weger gave chosen-prefix collisions for MD5 in 2007. In 2008 a team that included Stevens used them to obtain a rogue certificate authority, a certificate that browsers would have trusted to sign any website, and in 2012 the Flame malware used an MD5 chosen-prefix collision to pass as signed Microsoft software. For SHA-1, Leurent and Peyrin computed the first chosen-prefix collision in 2020 at a cost of about $2^{63.4}$ SHA-1 evaluations.

**What the definition really says.** For one fixed, unkeyed function such as SHA-256, the asymptotic definition is technically empty. Collisions exist, so some short, fast adversary simply has one pair written into its code and prints it; we cannot write it down only because nobody knows a SHA-256 collision. Textbooks fix this with a **hash family** $\{H_s\}_{s \in \mathcal S}$: a public value $s$, sometimes called a key although it is not secret, is chosen at random after the adversary is fixed, and the adversary must find a collision for $H_s$. For deployed hashes the useful reading is concrete: an adversary that runs for time $t$ should find a collision with probability not much above $t^2/2^n$, the success rate of the generic attack below.

<Quiz id="q2" />

## Preimages and second preimages {#preimages}

Two weaker properties describe inverting the hash.

> [!DEFINITION] Preimage and second-preimage resistance
> **Preimage resistance** (one-wayness): shown $h = H(m)$ for a random $m$, no efficient algorithm can produce an $m'$ satisfying $H(m') = h$.
> **Second-preimage resistance**: shown a message $m_1$, no efficient algorithm can produce a different message $m_2$ with $H(m_2) = H(m_1)$.

Preimage resistance lets a hash hide its input. With no structure to exploit, each guess hits $h$ with probability $2^{-n}$, so brute force takes about $2^n$ evaluations; for the SHA-256 digest of `hello`, about $2^{256}$. Second-preimage resistance protects a fixed object: a vendor has released a binary, and an attacker wants a malicious binary with the same digest, without being able to choose the first one.

> [!THEOREM] Collision resistance implies second-preimage resistance
> If $H$ is collision resistant, then $H$ is second-preimage resistant.

> [!PROOF]
> Suppose an algorithm $A$ finds second preimages. Build a collision finder: pick any message $m_1$, run $A$ on it to get $m_2 \ne m_1$ with $H(m_2) = H(m_1)$, and output the pair. It succeeds whenever $A$ does and costs one run of $A$, so a fast $A$ would contradict collision resistance.

The converse is false. A collision finder chooses both messages freely, so it can use the birthday attack of the next section at cost about $2^{n/2}$, while the best generic second-preimage attack, which has to match one given digest, costs about $2^n$. A function can therefore resist second preimages at $2^{n}$ and still give up collisions at $2^{n/2}$.

Collision resistance and preimage resistance are separate requirements, and neither implies the other in general.

- **Collision resistant but easy to invert on many digests.** Let $H$ be collision resistant with $n$-bit output, and define the $(n+1)$-bit function $H'(m) = 1 \,\|\, m$ when $m$ has exactly $n$ bits and $H'(m) = 0 \,\|\, H(m)$ otherwise. A collision of $H'$ must start with 0 (the other branch is one to one and its outputs start with 1), so it is a collision of $H$. Yet for every digest that starts with 1, a preimage is the digest with its first bit removed.
- **Hard to invert but easy to collide.** Let $H''(m) = H(\hat m)$, where $\hat m$ is $m$ with its last bit deleted. The messages $x \,\|\, 0$ and $x \,\|\, 1$ always collide, but a preimage of $H''$ gives a preimage of $H$ (delete its last bit), so $H''$ is as hard to invert as $H$.

![A triangle of three properties. At the top, collision resistance. A solid arrow labelled implies runs from it down to second-preimage resistance at the lower left, and a dashed arrow labelled does not imply runs back up. Preimage resistance sits at the lower right, joined to both by dotted lines labelled independent in general.](figures/hash-properties.svg)

*Figure 2. How the three properties relate. Of the three, collision resistance demands the most.*

> [!DEEPER] Going deeper: when collision resistance does give one-wayness
> The first counterexample works because digests starting with 1 almost never come from random long inputs. If $H$ shrinks its inputs a lot, say from $2n$ bits to $n$, and we measure preimage resistance on the digest of a *random* input, then collision resistance does imply it: a preimage finder given $H(m)$ usually returns some $m' \ne m$, because about $2^n$ inputs share that digest, and the pair $(m, m')$ is a collision. Rogaway and Shrimpton worked out exactly which implications hold under which definitions in 2004. The separation in the main text is about digests that random inputs rarely produce.

The generic costs, the work that succeeds against any function of output length $n$, sum up the comparison.

| Attack | Attacker is given | Generic cost |
|---|---|---|
| Collision | nothing | about $2^{n/2}$ |
| Second preimage | a message $m_1$ | about $2^n$ |
| Preimage | a digest $h$ | about $2^n$ |

SHA-256 and SHA-3 are believed to meet all three at these generic levels.

**Further properties.** Some uses need more than the three standard properties. *Near-collision resistance* asks that no one can find two messages whose digests differ in only a few bits; near-collisions are often the first step of a differential attack that later reaches a full collision. *Pseudorandomness* asks that the output look uniformly random whenever the input has enough entropy, which is what key derivation relies on. *Non-malleability* asks that from $H(m)$ alone no one can produce $H(m')$ for a related message $m'$, for instance one with $H(m') = H(m) \oplus \delta$. The length-extension attack at the end of this chapter is a failure of this last kind.

<Quiz id="q3" />

## The birthday attack {#birthday-attack}

The [birthday bound](/probability-for-cryptographers#birthday) says that $q$ uniform values from a set of size $N$ contain a repeat with probability about $1 - e^{-q^2/2N}$. That probability reaches one half near $q \approx 1.177\sqrt N$, which is why 23 people are enough for a shared birthday. A hash with $n$-bit output behaves like a random function into a set of size $N = 2^n$, and the attack follows directly.

> [!DEFINITION] Birthday attack
> Hash $q$ distinct messages $m_1, \dots, m_q$, storing each pair $(H(m_i), m_i)$ in a table indexed by the digest. When a new digest is already in the table, output the two messages.

> [!THEOREM] Generic collision search
> If the digests of distinct messages behave like independent uniform $n$-bit values, the birthday attack with $q$ evaluations finds a collision with probability at least $1 - e^{-q(q-1)/2^{n+1}}$. With $q \approx 1.177 \cdot 2^{n/2}$ this is at least one half, using $O(2^{n/2})$ time and $O(2^{n/2})$ memory.

> [!PROOF]
> The $i$-th new digest must avoid the $i$ distinct values already stored, so
>
> $$\Pr[\text{no collision}] = \prod_{i=1}^{q-1}\Bigl(1 - \frac{i}{2^n}\Bigr) \le \exp\Bigl(-\frac{q(q-1)}{2^{n+1}}\Bigr),$$
>
> using $1 - x \le e^{-x}$. At exactly $q = 2^{n/2}$ the bound gives $e^{-1/2} \approx 0.607$, so the success probability is only about 0.393 there. Raising $q$ by the factor 1.177 makes the exponent $\ln 2$ and the success probability one half.

In practice "about $2^{n/2}$ evaluations" is what matters. The next program runs the attack on SHA-256 cut to its first 32 bits, so that $2^{n/2} = 2^{16}$ and a collision appears in about a second.

```python title="birthday.py"
# Birthday attack on SHA-256 cut to its first 32 bits (n = 32): hash
# distinct messages, store each short digest, stop at the first repeat.
import hashlib


def attack(prefix):
    seen = {}
    for i in range(1 << 32):
        m = prefix + b"%d" % i
        d = hashlib.sha256(m).digest()[:4]
        if d in seen:
            return i + 1, seen[d], m, d
        seen[d] = m


q, m1, m2, d = attack(b"msg ")
print("evaluations:", q, " (2^16 =", 2 ** 16, ")")
print("collision:", m1, m2, "both start", d.hex())
print("full 256-bit digests equal:", hashlib.sha256(m1).digest() == hashlib.sha256(m2).digest())

runs = sorted(attack(b"run %d " % r)[0] for r in range(201))
print("median over 201 runs:", runs[100], " (1.177 * 2^16 =", round(1.177 * 2 ** 16), ")")
```

```text output-of="birthday.py"
evaluations: 63907  (2^16 = 65536 )
collision: b'msg 41961' b'msg 63906' both start 02e28e91
full 256-bit digests equal: False
median over 201 runs: 76488  (1.177 * 2^16 = 77136 )
```

The first collision came after 63,907 messages, close to $2^{16}$, and the median over 201 independent attacks is within one percent of $1.177 \cdot 2^{16}$. The two messages collide only in the truncated digest; their full SHA-256 digests differ.

**What the bound means for real digests.** At $10^9$ hash evaluations per second, a fast single machine, the generic collision search costs the following.

| Digest | $n$ | Work $2^{n/2}$ | Time at $10^9$ per second |
|---|---|---|---|
| CRC-32 | 32 | $2^{16} = 65{,}536$ | well under a second |
| 64-bit truncation | 64 | $2^{32} \approx 4.3 \times 10^{9}$ | about 4 seconds |
| MD5 | 128 | $2^{64} \approx 1.8 \times 10^{19}$ | about 585 years |
| SHA-1 | 160 | $2^{80} \approx 1.2 \times 10^{24}$ | about 38 million years |
| SHA-256 | 256 | $2^{128} \approx 3.4 \times 10^{38}$ | far longer than the age of the universe |
| SHA-512 | 512 | $2^{256} \approx 1.2 \times 10^{77}$ | far longer still |

Even an adversary with $2^{80}$ evaluations per second, far beyond any computer that exists, would need $2^{128}/2^{80} = 2^{48}$ seconds, about 9 million years, for a SHA-256 collision. SHA-256 therefore offers **128-bit collision resistance**, the level of a 128-bit key search. MD5 and SHA-1 fell to cryptanalysis well below these generic figures, and even generically a 128-bit digest is no longer a comfortable margin.

In general, an $n$-bit hash gives at most $n/2$ bits of collision resistance and at most $n$ bits of preimage resistance, so collision resistance is the property that fixes the digest length.

| Collision resistance wanted | Minimum digest | Examples |
|---|---|---|
| 80 bits | 160 bits | SHA-1 (deprecated) |
| 128 bits | 256 bits | SHA-256, BLAKE2s |
| 256 bits | 512 bits | SHA-512, BLAKE2b |

<Quiz id="q4" />

## Multicollisions {#multicollisions}

A **$k$-way multicollision** is a set of $k$ distinct messages with one digest. For a random function, the birthday reasoning extended to $k$ values suggests about $2^{n(k-1)/k}$ evaluations, which approaches $2^n$ as $k$ grows. In 2004 Joux showed that iterated hashes such as Merkle-Damgård (described [below](#merkle-damgard)) are far weaker: a $2^t$-way multicollision costs only about $t \cdot 2^{n/2}$ calls to the compression function.

The idea is to collide one block at a time. From the starting value, a birthday search finds two blocks $B_1 \ne B_1'$ that lead to the same chaining value $h_1$. From $h_1$, a second search finds $B_2 \ne B_2'$ leading to the same $h_2$, and so on for $t$ steps. Each step costs about $2^{n/2}$. Any message that takes one block from each pair, $B_1$ or $B_1'$, then $B_2$ or $B_2'$, passes through the same chaining values, so all $2^t$ choices have the same digest. For SHA-256, with $n = 256$ and $t = 128$, a $2^{128}$-way multicollision, about $3.4 \times 10^{38}$ messages with one digest, costs $128 \cdot 2^{128} = 2^{135}$ compressions, only 128 times the cost of one collision.

It also settles an old design question. Concatenating two hashes, $H_1(m) \,\|\, H_2(m)$ with $n$ bits each, looks as if it should give $2^n$ collision resistance. If $H_1$ is a Merkle-Damgård hash, an attacker builds a $2^{n/2}$-way multicollision of $H_1$ for about $(n/2) \cdot 2^{n/2}$ work. Among those $2^{n/2}$ messages, all with the same $H_1$ digest, a birthday search on $H_2$ is expected to find two that collide there too. The total is a small multiple of $2^{n/2}$, so the cascade is about as collision resistant as its stronger half.

## Finding collisions without memory {#rho}

The birthday attack stores every digest it computes, so its memory equals its time. At $n = 128$ it would hold about $2^{64}$ digests of 16 bytes each, $2^{68}$ bytes or 256 EiB, far more storage than anyone owns. The **rho method** finds a collision in the same $O(2^{n/2})$ time with constant memory.

Pick a start value $x_0$ and iterate the hash: $x_{i+1} = H(x_i)$, where inputs and outputs are both $n$-bit strings. Because there are only $2^n$ possible values, the sequence must eventually revisit one; by the birthday bound this happens after about $2^{n/2}$ steps. From then on it cycles. Drawn on paper, the path is a tail leading into a loop, the shape of the Greek letter $\rho$. Where the tail joins the loop, two different values lead to the same next value: the last tail value $x_{i-1}$ and the last loop value $x_{j-1}$ both map to the join point. That pair is a collision, as long as the start value is not itself on the loop, in which case there is no tail and no collision.

Floyd's cycle-finding algorithm locates the join point with two values in memory. A tortoise moves one step at a time and a hare two steps; once both are on the loop the hare gains one step per move, so they meet. Then the tortoise goes back to $x_0$ and both move one step at a time. They arrive at the join point together, and the step before that, they hold the two colliding inputs. The program in the box below runs this on SHA-256 cut to 32 bits and finds a collision after 147,397 hash calls with two values stored, where the table attack above stored a digest for almost every one of its 63,907 evaluations.

<details><summary>Full program: rho with Floyd's cycle finding</summary>

```python title="rho.py"
# Pollard's rho with Floyd's cycle finding on SHA-256 cut to 32 bits.
# It walks x -> H(x) and keeps only two values, yet finds a collision.
import hashlib

calls = 0


def H(x):                                 # 4 bytes in, first 4 bytes of SHA-256 out
    global calls
    calls += 1
    return hashlib.sha256(x).digest()[:4]


def rho(x0):
    slow, fast = H(x0), H(H(x0))          # phase 1: tortoise and hare
    while slow != fast:
        slow, fast = H(slow), H(H(fast))
    slow = x0                             # phase 2: restart one pointer at x0
    if slow == fast:
        return None                       # x0 lies on the cycle: no collision
    while H(slow) != H(fast):
        slow, fast = H(slow), H(fast)
    return slow, fast                     # different inputs, same output


a, b = rho(b"seed")
print("collision:", a.hex(), b.hex(), "->", H(a).hex(), H(b).hex())
print("inputs differ:", a != b, " outputs equal:", H(a) == H(b))
print("hash calls:", calls, " values stored: 2")
```

```text output-of="rho.py"
collision: 3b32be2d 75a39175 -> a85862e4 a85862e4
inputs differ: True  outputs equal: True
hash calls: 147397  values stored: 2
```

</details>

Floyd's method needs a few times more evaluations and runs strictly in sequence. **Distinguished points** remove both limits. Call a value distinguished if its first $d$ bits are zero. Many machines each start their own walk and report only the distinguished values they reach, together with the start and the length of the walk, to a central server. When two walks reach the same distinguished point, they merged somewhere before it, and replaying the two walks from their starts finds the merge, which is a collision. The memory is one entry per distinguished point, the work divides across machines, and this is how large collision searches are run in practice, including the 2020 SHA-1 chosen-prefix collision.

<Quiz id="q5" />

## The Merkle-Damgård construction {#merkle-damgard}

A function with a fixed input size is much easier to design and analyse than one that takes any length. Merkle and Damgård, independently and both at CRYPTO 1989, showed how to extend such a function to any length while keeping collision resistance. Their construction is the skeleton of MD5, SHA-1 and SHA-2.

> [!DEFINITION] Compression function
> A compression function is a map $f : \{0,1\}^n \times \{0,1\}^b \to \{0,1\}^n$. Its inputs are the current chaining value, $n$ bits long, and one $b$-bit block of the message; its output is the next chaining value, again of $n$ bits.

The message is first padded. Append a single 1 bit, then 0 bits until the length is $b - 64$ modulo $b$, then the original length of the message in bits as a 64-bit big-endian number. The padded message splits into $t$ blocks $m_1, \dots, m_t$ of $b$ bits, and the hash runs $f$ along them from a fixed public initial value $\mathrm{IV}$:

$$
\begin{aligned}
h_0 &= \mathrm{IV},\\
h_i &= f(h_{i-1}, m_i) \quad (i = 1, \dots, t),\\
H(m) &= h_t .
\end{aligned}
$$

![A row of three boxes labelled f. A value IV enters the first from the left. Block m1 enters the first box from above, block m2 the second, and the third block, which holds m3 followed by the padding and the length field, enters the third. Arrows labelled h1 and h2 carry the chaining value from box to box, and the last box outputs h3, which is the digest H(m).](figures/md-chain.svg)

*Figure 3. The Merkle-Damgård chain. The digest is the last chaining value.*

For SHA-256, $n = 256$ and $b = 512$. A 400-bit message fits in one block: 400 message bits, the 1 bit, 47 zero bits and the 64-bit length field holding 400, for $400 + 1 + 47 + 64 = 512$. A 600-bit message needs two blocks: the first holds 512 message bits, and the second holds the remaining 88 bits followed by the 1 bit, 359 zero bits and the length field. The box below contains a complete SHA-256 written this way, checked against the standard's test vector and against `hashlib`; it confirms 112 padding bits and one block for the 400-bit message and 424 padding bits and two blocks for the 600-bit one.

<details><summary>Full program: SHA-256 as a Merkle-Damgård hash</summary>

```python title="sha256_toy.py"
# A Merkle-Damgard hash written out in full: SHA-256 from FIPS 180-4.
# For learning only; real systems use a vetted library. Unlike hashlib,
# compress_all() may start from any chaining value, not only the IV.
import hashlib

MASK = 0xFFFFFFFF


def first_primes(count):
    found, n = [], 2
    while len(found) < count:
        if all(n % p for p in found):
            found.append(n)
        n += 1
    return found


def int_root(x, k):                    # largest r with r**k <= x
    lo, hi = 0, 1 << (x.bit_length() // k + 1)
    while lo < hi:
        mid = (lo + hi + 1) // 2
        lo, hi = (mid, hi) if mid ** k <= x else (lo, mid - 1)
    return lo


# Constants are computed: 32 fractional bits of cube roots (K) and of
# square roots (IV) of the first primes, as the standard defines them.
P = first_primes(64)
K = [int_root(p << 96, 3) & MASK for p in P]
IV = [int_root(p << 64, 2) & MASK for p in P[:8]]


def rotr(x, r):
    return ((x >> r) | (x << (32 - r))) & MASK


def f(h, block):                       # compression: 256-bit h, 512-bit block
    w = [int.from_bytes(block[i:i + 4], "big") for i in range(0, 64, 4)]
    for t in range(16, 64):
        x, y = w[t - 15], w[t - 2]
        s0 = rotr(x, 7) ^ rotr(x, 18) ^ (x >> 3)
        s1 = rotr(y, 17) ^ rotr(y, 19) ^ (y >> 10)
        w.append((w[t - 16] + s0 + w[t - 7] + s1) & MASK)
    a, b, c, d, e, ff, gg, hh = h        # the eight working words
    for t in range(64):
        t1 = hh + (rotr(e, 6) ^ rotr(e, 11) ^ rotr(e, 25))
        t1 = (t1 + ((e & ff) ^ (~e & gg)) + K[t] + w[t]) & MASK
        t2 = (rotr(a, 2) ^ rotr(a, 13) ^ rotr(a, 22)) + ((a & b) ^ (a & c) ^ (b & c))
        a, b, c, d, e, ff, gg, hh = (t1 + t2) & MASK, a, b, c, (d + t1) & MASK, e, ff, gg
    # feed-forward: add the input chaining value word by word, mod 2^32
    return [(u + v) & MASK for u, v in zip(h, (a, b, c, d, e, ff, gg, hh))]


def md_pad(nbytes):                    # 0x80, zeros, 64-bit length in bits
    zeros = (55 - nbytes) % 64
    return b"\x80" + bytes(zeros) + (8 * nbytes).to_bytes(8, "big")


def compress_all(state, data):         # run f over whole 64-byte blocks
    for i in range(0, len(data), 64):
        state = f(state, data[i:i + 64])
    return b"".join(x.to_bytes(4, "big") for x in state)


def sha256(msg):
    return compress_all(IV, msg + md_pad(len(msg)))


if __name__ == "__main__":
    abc = "ba7816bf8f01cfea414140de5dae2223b00361a396177a9cb410ff61f20015ad"
    print("SHA-256('abc') matches FIPS 180-4:", sha256(b"abc").hex() == abc)
    same = all(sha256(b"x" * n) == hashlib.sha256(b"x" * n).digest() for n in range(130))
    print("matches hashlib for 130 message lengths:", same)
    for bits in (400, 600):
        n = bits // 8
        total = n + len(md_pad(n))
        print(f"{bits}-bit message: {8 * len(md_pad(n))} padding bits, {total // 64} block(s)")
```

```text output-of="sha256_toy.py"
SHA-256('abc') matches FIPS 180-4: True
matches hashlib for 130 message lengths: True
400-bit message: 112 padding bits, 1 block(s)
600-bit message: 424 padding bits, 2 block(s)
```

</details>

The length field is essential. Without it, padding with zeros alone would map the message `abc` and the message `abc` followed by a zero byte to the same padded string, a collision for free. With the length at the end, two messages of different lengths always end in different final blocks.

> [!THEOREM] Merkle-Damgård preserves collision resistance
> A collision-resistant compression function $f$ yields a collision-resistant hash $H$, provided the padding ends with the message length.

> [!PROOF]
> Suppose $m \ne m'$ and $H(m) = H(m')$, with padded blocks $m_1, \dots, m_t$ and $m'_1, \dots, m'_{t'}$ and chaining values $h_i$ and $h'_i$. We find a collision of $f$.
>
> 1. **Different lengths.** If $|m| \ne |m'|$, the length fields differ, so the last blocks differ: $m_t \ne m'_{t'}$. The last calls $f(h_{t-1}, m_t)$ and $f(h'_{t'-1}, m'_{t'})$ have different inputs and the same output $H(m) = H(m')$, a collision of $f$.
> 2. **Equal lengths.** Then $t = t'$, and since $m \ne m'$ some block differs. Let $j$ be the largest index at which the input pairs $(h_{j-1}, m_j)$ and $(h'_{j-1}, m'_j)$ differ. At every later index the inputs agree, so the outputs agree, and at index $j$ the outputs are equal: either $j = t$ and both are the digest, or $h_j$ and $h'_j$ are the next chaining inputs, which agree by the choice of $j$. So $f(h_{j-1}, m_j) = f(h'_{j-1}, m'_j)$ with different inputs. Such a $j$ exists, because if every input pair agreed, every block would agree.
>
> Each case turns a collision of $H$ into a collision of $f$ at the cost of hashing two messages, so a fast collision finder for $H$ would be a fast one for $f$.

The theorem divides the work: a designer needs only a secure fixed-size compression function. The construction also has a structural weakness, shown in the section on [length extension](#length-extension).

<Quiz id="q6" />

## Compression functions from block ciphers {#block-cipher-compression}

A [block cipher](/block-ciphers-and-spn) $E_k(x)$ already mixes a key and a block thoroughly, so it is a natural source of compression functions. The best known design, **Davies-Meyer**, uses the message block as the key and the chaining value as the plaintext:

$$f(h, m) = E_m(h) \oplus h.$$

The final XOR with $h$, the **feed-forward**, is what makes it one-way. Without it, $f(h, m) = E_m(h)$ could be run backwards: for any target output $y$ and any block $m$ of the attacker's choice, $h = E_m^{-1}(y)$ is an input that maps to $y$. Two other designs place the chaining value in the key instead: Matyas-Meyer-Oseas (MMO) and Miyaguchi-Preneel (MP),

$$
\begin{aligned}
f_{\mathrm{MMO}}(h, m) &= E_h(m) \oplus m,\\
f_{\mathrm{MP}}(h, m) &= E_h(m) \oplus m \oplus h.
\end{aligned}
$$

![Three compression designs side by side, each ending in a feed-forward XOR. Davies-Meyer: the message block m enters the key input of the cipher E from above, the chaining value h enters the data input from the left and also bypasses the cipher into an XOR at the output. Matyas-Meyer-Oseas: h is the key, m is the data input and m bypasses into the XOR. Miyaguchi-Preneel: h is the key, m is the data input, and both m and h bypass into the XOR.](figures/compression-designs.svg)

*Figure 4. Davies-Meyer, Matyas-Meyer-Oseas and Miyaguchi-Preneel. Each output is the cipher's output XORed with values that bypass the cipher.*

Preneel, Govaerts and Vandewalle examined all 64 functions of the form $E_a(b) \oplus c$, with each of $a$, $b$ and $c$ chosen from $h$, $m$, $h \oplus m$ and a constant. In the ideal-cipher model, where $E$ is treated as a random permutation for each key, exactly 12 of them are secure, and these three are among the 12.

SHA-2 uses the Davies-Meyer pattern with a cipher designed for the purpose. In SHA-256 the "cipher" is a 64-round function on a 256-bit state, keyed by the 512-bit block through a message schedule that stretches the block's 16 words into 64, and the feed-forward is word-wise addition modulo $2^{32}$ instead of XOR: the output is the mixed state plus $h$. The [full program above](#merkle-damgard) shows both parts. The Whirlpool hash uses Miyaguchi-Preneel.

> [!DEEPER] Going deeper: fixed points of Davies-Meyer
> For any block $m$, the chaining value $h = E_m^{-1}(0)$ satisfies $f(h, m) = 0 \oplus h = h$: hashing the block $m$ leaves the chaining value unchanged. A Davies-Meyer function therefore has fixed points that anyone can compute. They do not break collision resistance of the padded hash, because the attacker cannot choose $h$ to equal the IV and the length field changes with every repeated block, but they are a building block of second-preimage attacks on very long messages, one of the motivations for the HAIFA design in the [last section](#strengthened).

## Length extension {#length-extension}

A Merkle-Damgård digest is the complete final chaining value, so the computation can be resumed from it. Someone holding $H(m)$ and $|m|$, though not $m$ itself, can keep hashing. Let $\mathrm{pad}(m)$ be the padding that $H$ appended to $m$. Then for any extra data $m'$,

$$H\bigl(m \,\|\, \mathrm{pad}(m) \,\|\, m'\bigr)$$

is obtained by starting the chain at $h_t = H(m)$ in place of the IV and running $f$ over the blocks of $m'$ and its own padding, whose length field now counts the whole longer message. No part of $m$ is needed.

![Two chains of compression boxes. The upper chain is the server's: from IV, blocks m1 and m2 followed by the padding enter boxes f and give H(m). A dashed arrow copies H(m) down to the start of the lower chain, which is the attacker's: blocks m'1 and then m'2 followed by new padding enter boxes f and give H of m, pad and m' together. A note says the attacker never sees m.](figures/length-extension.svg)

*Figure 5. Length extension. The attacker's chain starts where the server's ended.*

This breaks the most natural way to build a MAC from a hash, $\mathrm{tag} = H(k \,\|\, m)$ with a secret key $k$. Suppose a server authenticates the request `amount=100` this way with SHA-256. An attacker who sees the tag and guesses the key length can compute a valid tag for `amount=100`, followed by the padding bytes, followed by `&amount=999`. If the server's parser lets the last value of a repeated parameter win, the forged request pays 999.

```python title="length_ext.py"
# Length extension on the naive MAC tag = SHA-256(key || message).
# The attacker knows the tag and the length of key || message, not the key.
import hashlib
from sha256_toy import compress_all, md_pad

key = b"server-secret-16"                   # 16 bytes the attacker never sees
msg = b"amount=100"
tag = hashlib.sha256(key + msg).digest()    # sent along with msg

L = len(key) + len(msg)                     # the attacker guesses 16 + 10 = 26
glue = md_pad(L)                            # the padding the server's hash added
ext = b"&amount=999"
state = [int.from_bytes(tag[i:i + 4], "big") for i in range(0, 32, 4)]
forged = compress_all(state, ext + md_pad(L + len(glue) + len(ext)))

print("glue:", len(glue), "bytes:", glue.hex())
print("forged message:", msg + glue[:1], "...", glue[-1:] + ext)
print("forged tag:", forged.hex())
real = hashlib.sha256(key + msg + glue + ext).digest()
print("server computes the same tag:", forged == real)
```

```text output-of="length_ext.py"
glue: 38 bytes: 80000000000000000000000000000000000000000000000000000000000000000000000000d0
forged message: b'amount=100\x80' ... b'\xd0&amount=999'
forged tag: 134ec88cc1f4e3217a5f562ac4725190df7f646d666af2cd5fa6f386097fccac
server computes the same tag: True
```

The glue is the byte 0x80, 29 zero bytes and the 8-byte length field, whose last byte 0xd0 is 208, the bit length of the 26-byte key and message. The program needs the toy SHA-256 because `hashlib` cannot start from a chosen chaining value, and it confirms with `hashlib` that the server computes exactly the forged tag. In terms of the [further properties](#preimages), length extension is a malleability: from $H(x)$ alone the attacker produced the digest of a related input.

<Quiz id="q7" />

## Defences: HMAC, sponges and truncation {#defences}

Three standard designs stop length extension.

- **HMAC** wraps the hash twice. With the key $k$ padded with zeros to one block (a key longer than a block is hashed first), and two constants ipad (the byte 0x36 repeated) and opad (the byte 0x5C repeated),
  $$\mathrm{HMAC}_k(m) = H\bigl((k \oplus \mathrm{opad}) \,\|\, H((k \oplus \mathrm{ipad}) \,\|\, m)\bigr).$$
  The chain an attacker could extend is the inner one, and its final value is never shown. The tag is the output of the outer hash, whose input is one key block followed by the inner digest, so changing the message changes the outer input in a way the attacker cannot predict.
- **A sponge such as SHA-3** outputs only part of its internal state and keeps the rest, the capacity, hidden, so the digest is not enough to resume hashing.
- **Truncation** outputs only part of the final chaining value. SHA-224 and SHA-384 drop 32 and 128 bits of their internal state, which an attacker would have to guess before extending.

HMAC needs less from the hash than one might expect. Bellare proved in 2006 that HMAC is a pseudorandom function as long as the compression function is a [pseudorandom function](/pseudorandomness) when keyed through its chaining value. Collision resistance of the hash is not required, which is why HMAC-MD5 is still considered a PRF even though MD5 collisions take seconds. Every PRF is a secure MAC, so HMAC also meets the [EUF-CMA](/indistinguishability-and-unforgeability) forgery notion. The box below builds HMAC-SHA-256 from its definition, matches the first test case of the published HMAC-SHA-256 test vectors and Python's `hmac` module, and shows that the length-extension trick produces a wrong tag.

<details><summary>Full program: HMAC from its definition</summary>

```python title="hmac_toy.py"
# HMAC-SHA-256 from its definition (RFC 2104), checked against the hmac
# module and RFC 4231 test case 1. For learning; use the hmac module.
import hashlib
import hmac
from sha256_toy import compress_all, md_pad

B = 64                                      # SHA-256 block size in bytes


def my_hmac(key, msg):
    if len(key) > B:
        key = hashlib.sha256(key).digest()
    key = key.ljust(B, b"\x00")
    ipad = bytes(x ^ 0x36 for x in key)
    opad = bytes(x ^ 0x5C for x in key)
    inner = hashlib.sha256(ipad + msg).digest()
    return hashlib.sha256(opad + inner).digest()


rfc = "b0344c61d8db38535ca8afceaf0bf12b881dc200c9833da726e9376c2e32cff7"
print("RFC 4231 case 1:", my_hmac(b"\x0b" * 20, b"Hi There").hex() == rfc)
key, msg = b"server-secret-16", b"amount=100"
tag = my_hmac(key, msg)
print("matches hmac module:", tag == hmac.new(key, msg, hashlib.sha256).digest())

# The length-extension trick, tried on the HMAC tag, gives a wrong tag.
L = B + len(msg)                            # inner input: key block + msg
glue, ext = md_pad(L), b"&amount=999"
state = [int.from_bytes(tag[i:i + 4], "big") for i in range(0, 32, 4)]
guess = compress_all(state, ext + md_pad(L + len(glue) + len(ext)))
print("extension forges HMAC:", hmac.compare_digest(guess, my_hmac(key, msg + glue + ext)))
```

```text output-of="hmac_toy.py"
RFC 4231 case 1: True
matches hmac module: True
extension forges HMAC: False
```

</details>

**Comparing tags.** A verifier must compare the received tag with the correct one in constant time. The ordinary comparison stops at the first byte that differs, so its running time reveals how many leading bytes of a guess were right. An attacker who can measure that time forges a tag one byte at a time: about 256 guesses fix the first byte, 256 more the second, and so on, so a 32-byte tag falls after about $32 \cdot 256 = 8192$ guesses instead of $2^{256}$. Python provides `hmac.compare_digest`, which takes the same time wherever the difference lies.

## Wide pipe, HAIFA and chopped outputs {#strengthened}

Joux's multicollisions, long-message attacks and length extension all exploit the same fact: the chaining value is no larger than the digest, and the chain carries no information about where in the message it is. Three variants of Merkle-Damgård address this.

- **Wide pipe** makes the internal chaining value larger than the output, for example $2n$ bits for an $n$-bit digest, and truncates at the end. An internal collision then costs about $2^n$ by the birthday bound instead of $2^{n/2}$, which defeats multicollision constructions built from internal collisions. SHA-512/256 follows this design: its state is 512 bits and its output 256 bits.
- **HAIFA** feeds the number of bits hashed so far (and optionally a salt) into every call of the compression function, $h_i = f(h_{i-1}, m_i, \text{count}_i)$. The same block at two positions is then hashed differently, which stops the fixed-point and long-message attacks and makes domain separation easy. BLAKE and BLAKE2 are built this way.
- **Chopped Merkle-Damgård** truncates the final output, as SHA-224, SHA-384 and SHA-512/224 do. Each bit dropped is a bit a length-extension attacker must guess.

A last exercise: a service authenticates requests with $\mathrm{tag} = H(k \,\|\, m)$, and the team can switch $H$ to SHA-256, SHA-224 or SHA-512/256 without changing anything else. For each choice, what does a length-extension attacker need to guess?

> [!SOLUTION] Show solution
> 1. **SHA-256.** The 256-bit digest is the whole chaining value. The attacker guesses only the length of the key, a handful of tries, and then extends as in the program above. The scheme is broken.
> 2. **SHA-224.** The state is 256 bits and the output 224 bits, so 32 bits of the final chaining value are hidden. The attacker must guess them: $2^{32}$, about 4.3 billion candidates, and each guess can be tested only by submitting a forged request. That is a real barrier against an online server but a thin margin, and it is no proof of security.
> 3. **SHA-512/256.** The state is 512 bits and the output 256 bits, so 256 bits are hidden and guessing costs about $2^{256}$. The extension attack is hopeless.
> 4. The clean fix in all three cases is HMAC, or a hash that was designed to be used with a key, such as SHA-3 or keyed BLAKE2, whose security does not rest on hidden state bits.

<Quiz id="q8" />

The next chapter, on [SHA-2, SHA-3 and modern hash functions](/sha-2-sha-3-and-modern-hashes), opens the SHA-256 compression function round by round and then turns to the sponge, the design that removed length extension from the structure itself.

