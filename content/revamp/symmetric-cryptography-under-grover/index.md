---
title: "Symmetric Cryptography and Hashing under Grover"
slug: "symmetric-cryptography-under-grover"
date: "2026-12-24"
updated: "2026-12-24"
description: "Why Shor's algorithm finds nothing to attack in AES or SHA-2, what Grover's search really costs once circuits are counted and depth is limited, how NIST's five security categories turn that cost into a yardstick, why quantum collision search and superposition attacks do not threaten deployed systems, and which symmetric choices to make."
tags: [quantum-computing, cryptography, grover, aes, sha-2, sha-3, maxdepth, nist-security-categories, even-mansour]
series: "quantum-computing"
series_order: 29
teaches: [qc-why-shor-misses-symmetric, qc-grover-depth-limited-cost, qc-maxdepth, qc-nist-security-categories, qc-bht-collision-search, qc-parallel-collision-search, qc-q1-q2-attack-models, qc-even-mansour-simon-attack, qc-post-quantum-symmetric-choices, qc-cnsa-2]
mentions: [aes-state-and-rounds, aes-mixcolumns, ecb-mode, ctr-mode, aes-gcm, crypto-birthday-bound, crypto-merkle-damgard, crypto-length-extension-attack, crypto-hmac, sponge-construction, shake-xof, cshake-kmac-tuplehash, qc-grover-key-search, qc-grover-parallelism, qc-simon-algorithm, qrom]
prerequisites: [grovers-search, deutsch-jozsa-and-simon, what-quantum-computers-cannot-do, what-shor-breaks]
merged_from: []
---

In the previous chapter a large quantum computer running Shor's algorithm defeated RSA, elliptic curves and finite-field Diffie-Hellman completely, by turning each of their hard problems into a polynomial-time calculation. This chapter asks the same question about the other half of cryptography, the block ciphers, hash functions and message authentication codes (MACs, keyed hashes whose tag only a holder of the key can compute) that carry almost all of the actual data. The answer is very different. These primitives offer Shor's algorithm nothing to work with, and the only general quantum attack on them is Grover's search, which weakens them by an amount that can be calculated and repaired with larger parameters.

The chapter recalls just enough about AES and hash functions to say what an attacker would search for. It then prices Grover's search with real circuit counts and a limit on how long a computation may run, turns that price into NIST's five security categories, looks at two attacks that sound dramatic on paper, and ends with a table of what to use.

**Prerequisites:** [Grover's search](/grovers-search) and its [first look at keys and hashes](/grovers-search#crypto), [Simon's algorithm](/deutsch-jozsa-and-simon#simon), [what Shor's algorithm breaks](/what-shor-breaks), and [what a square-root speed-up buys](/what-quantum-computers-cannot-do#square-root).

## Why Shor's algorithm has nothing to grab {#no-structure}

A symmetric cipher uses one secret key shared by sender and receiver, and encryption and decryption are a pair of inverse functions selected by that key. The cryptography series builds them in [block ciphers and SPNs](/block-ciphers-and-spn); here we need only the definition.

> [!DEFINITION] Block cipher
> Fix a block length of $b$ bits and a key length of $\kappa$ bits. A block cipher is then a family of functions $E_k:\{0,1\}^b\to\{0,1\}^b$, one for each key $k\in\{0,1\}^\kappa$. Each $E_k$ is a bijection, that is, a permutation of the $2^b$ possible blocks, and both $E_k$ and $E_k^{-1}$ are fast to compute when $k$ is known. Decryption undoes encryption: $\mathrm{Dec}_k(\mathrm{Enc}_k(m)) = m$.

The security goal is that, for a random key the attacker does not know, $E_k$ cannot be told apart from a permutation chosen uniformly at random from all permutations of $b$-bit blocks (a [pseudorandom permutation](/pseudorandomness)). The cipher meets this goal while choosing from a tiny corner of the space. With 4-bit blocks there are $16! \approx 2.09 \times 10^{13}$ permutations of the 16 possible blocks, and a toy cipher with a 16-bit key can reach at most 65,536 of them. With 128-bit blocks the count $(2^{128})!$ is a number about $2^{135}$ binary digits long, while AES-128 has $2^{128}$ keys. A good design makes this small, specially built subset pass every efficient test that a truly random permutation would pass. If the design succeeds, the best attack left is to try keys.

That is also why Shor's algorithm does not apply. Shor turns factoring and discrete logarithms into finding the period of a function, and the quantum Fourier transform is what finds the period. A well-designed cipher has no periodic function to offer: if $k \mapsto E_k(m)$ repeated in any regular pattern, that pattern would already be a classical weakness. The quantum attacker is left with Grover's general-purpose search, which sits in the [square-root tier](/what-quantum-computers-cannot-do#tiers) of speed-ups and so only weakens the cipher.

> [!WARNING]
> "No exploitable structure" is the designers' goal, supported by decades of failed cryptanalysis. It is not a theorem. A new structural attack, classical or quantum, would change the picture; this chapter assumes, as the field does, that none is known for AES or SHA-2.

<Quiz id="q1" />

## AES and its modes in brief {#aes-recap}

AES is the cipher an attacker would most like to search, so its shape matters for the circuit costs later on. The full design, with the key schedule, is in [the AES chapter](/aes-rijndael), and its hardware form in [AES inside out](/aes-inside-out). NIST standardised AES in 2001 with a 128-bit block and keys of 128, 192 or 256 bits, which use $N_r = 10$, 12 or 14 rounds.

The 16-byte state is a $4 \times 4$ grid of bytes $s_{rc}$ (row $r$, column $c$), and a round applies four steps:

- **SubBytes** replaces each byte by an S-box lookup. The S-box takes the inverse of the byte in the field $\mathbb{F}_{2^8} = \mathbb{F}_2[x]/(x^8+x^4+x^3+x+1)$, sending 0 to 0, and then applies a fixed affine map. Inversion is highly nonlinear, which defends AES against the differential and linear cryptanalysis that defeated older designs.
- **ShiftRows** rotates row $r$ left by $r$ bytes, so the four bytes of one column land in four different columns.
- **MixColumns** multiplies each column by a fixed matrix with rows (2 3 1 1), (1 2 3 1), (1 1 2 3) and (3 1 1 2), computed in $\mathbb{F}_{2^8}$, where "2" means the field element $x$.
- **AddRoundKey** XORs a 128-bit round key $K_i$, derived from the master key by the key schedule, into the state. It is the only step that uses the key; the other three are public.

ShiftRows and MixColumns together spread the influence of each byte (diffusion): two rounds are enough for each byte of the state to be affected by all sixteen bytes of the input. A nonlinear layer, a linear mixing layer and key mixing, repeated, make AES a substitution-permutation network (SPN). Figure 1 shows the order of the steps. Decryption applies the inverse steps in reverse order, and the inverse S-box is again a table lookup.

![On the left, a vertical flow: plaintext, AddRoundKey with K0, then a dashed box of SubBytes, ShiftRows, MixColumns and AddRoundKey with Ki repeated for rounds 1 to Nr minus 1, then a final round of SubBytes, ShiftRows and AddRoundKey with the last key, then ciphertext. On the right, the state as a 4 by 4 grid of bytes with rows and columns numbered 0 to 3, and the note that Nr is 10, 12 or 14 for 128, 192 or 256-bit keys.](figures/aes-round.svg)

*Figure 1. AES: one key addition, $N_r - 1$ full rounds, and a last round without MixColumns.*

Multiplying a byte by 2 in $\mathbb{F}_{2^8}$ is a left shift, unless the top bit is set. Then the shift produces $x^8$, which must be reduced: for the byte 0x80, which is $x^7$, the product is $x^8 = x^4 + x^3 + x + 1$, the byte 0x1B. The plain integer answer, 0x100, would not fit in a byte. The program below applies the MixColumns matrix to one column. It is for learning only; real systems use a vetted library. A column holding just 0x01 at the top comes out as 02 01 01 03, the first column of the matrix, so one nonzero byte spreads to all four positions. The last line checks a column from the worked example in the AES standard.

```python title="mixcolumns.py"
# AES MixColumns on one column, written from FIPS 197 for learning only;
# real systems use a vetted library.
def xtime(a):                         # multiply a byte by x (the element 2)
    a <<= 1
    return a ^ 0x11B if a & 0x100 else a     # reduce by x^8 + x^4 + x^3 + x + 1

def mul(a, c):                        # a times the small constant c = 1, 2 or 3
    return {1: a, 2: xtime(a), 3: xtime(a) ^ a}[c]

M = [[2, 3, 1, 1], [1, 2, 3, 1], [1, 1, 2, 3], [3, 1, 1, 2]]

def mix(col):
    out = []
    for row in M:
        b = 0
        for c, a in zip(row, col):
            b ^= mul(a, c)
        out.append(b)
    return out

show = lambda col: " ".join(f"{b:02x}" for b in col)
print("2 * 80 =", f"{xtime(0x80):02x}")
print("mix(01 00 00 00) =", show(mix([0x01, 0, 0, 0])))
fips = mix([0xD4, 0xBF, 0x5D, 0x30])  # FIPS 197 Appendix B, round 1, column 0
print("mix(d4 bf 5d 30) =", show(fips), "| matches FIPS 197:", fips == [0x04, 0x66, 0x81, 0xE5])
```

```text id="mixcolumns-out"
2 * 80 = 1b
mix(01 00 00 00) = 02 01 01 03
mix(d4 bf 5d 30) = 04 66 81 e5 | matches FIPS 197: True
```

**Modes.** A block cipher encrypts one block, and a mode of operation turns it into a way to encrypt messages ([classical modes](/ecb-cbc-and-classical-modes), [counter mode](/counter-mode-and-malleability)). ECB encrypts each block on its own, so equal plaintext blocks give equal ciphertext blocks, which is fatal for structured data such as images or database records. Counter mode (CTR) takes a fresh nonce $\nu$, builds the keystream $E_k(\nu\|0), E_k(\nu\|1), \dots$ and XORs it with the message. It acts as a one-time pad whose pad is computed, and decryption is the same operation. Two rules follow from that. A nonce must not repeat under one key, because $c_1 = m_1 \oplus s$ and $c_2 = m_2 \oplus s$ give $c_1 \oplus c_2 = m_1 \oplus m_2$ with the keystream $s$ cancelled. And CTR on its own gives confidentiality without integrity: flipping a ciphertext bit flips the same plaintext bit. AES-GCM (Galois/Counter Mode) adds a tag computed by evaluating a polynomial over the ciphertext in $\mathbb{F}_{2^{128}}$, so changes are detected ([AES-GCM](/aes-gcm-and-chacha20-poly1305)). Authenticated encryption with associated data (AEAD) of this kind is what a key-encapsulation mechanism (KEM, the public-key step that agrees a shared secret) hands that secret to in hybrid encryption, which makes it the symmetric half of every post-quantum protocol in the chapters ahead.

## Hash functions in brief {#hash-recap}

A hash function $H:\{0,1\}^*\to\{0,1\}^n$ maps an input of any length to an $n$-bit digest and uses no key; SHA-256 has $n = 256$. The [hash functions chapter](/hash-functions-and-merkle-damgard) treats three requirements:

- **preimage resistance**: from a digest $y$ alone, nobody can feasibly produce an input $x$ with $H(x) = y$;
- **second-preimage resistance**: from one input $x_1$, nobody can feasibly produce a different input $x_2$ with the same digest;
- **collision resistance**: nobody can feasibly produce two different inputs $x_1 \ne x_2$ with the same digest, both chosen freely.

Collisions certainly exist, since unboundedly many inputs share $2^n$ outputs; the requirement is that finding one is out of computational reach. Generic attacks, which treat $H$ as a black box, set the scale. A preimage guess succeeds with probability $2^{-n}$, so about $2^n$ guesses are needed. Collisions are far cheaper because of the birthday effect. Hash $q$ inputs: they form $\binom q2 \approx q^2/2$ pairs, each colliding with probability $2^{-n}$, so the expected number of colliding pairs is $q^2/2^{n+1}$. Setting it to 1 gives

$$
q = \sqrt{2^{n+1}} = \sqrt2 \cdot 2^{n/2}.
$$

A SHA-256 collision therefore costs about $2^{128}$ hashes rather than $2^{256}$, and a hash meant to give 128-bit collision security needs a 256-bit output. The program below runs the birthday search 400 times on a 24-bit toy hash, SHA-256 cut to three bytes, with a different input prefix in each trial.

```python title="birthday.py"
# Birthday search on a 24-bit toy hash (SHA-256 cut to 3 bytes). For learning
# only; real systems use full-length hashes from a vetted library.
import hashlib
from statistics import median

n = 24

def h(trial, i):                      # trial number selects a fresh hash function
    return hashlib.sha256(f"{trial}:{i}".encode()).digest()[:n // 8]

def first_collision(trial):           # hash 0, 1, 2, ... until a digest repeats
    seen = set()
    i = 0
    while (d := h(trial, i)) not in seen:
        seen.add(d)
        i += 1
    return i + 1                      # number of hashes computed

counts = [first_collision(t) for t in range(400)]
half = 2 ** (n // 2)
print(f"n = {n}, 2^(n/2) = {half}, preimage search would need about {2 ** n}")
print(f"median hashes to a collision: {median(counts):.0f} = {median(counts) / half:.2f} * 2^(n/2)")
print(f"fewest {min(counts)}, most {max(counts)} over {len(counts)} trials")
```

```text id="birthday-out"
n = 24, 2^(n/2) = 4096, preimage search would need about 16777216
median hashes to a collision: 4902 = 1.20 * 2^(n/2)
fewest 162, most 14713 over 400 trials
```

The median of 1.20 times $2^{12}$ is close to the exact median $1.18 \cdot 2^{n/2}$ worked out in the [birthday bound](/probability-for-cryptographers#birthday), and about 4,900 hashes find a collision where a preimage would take about 16.8 million.

**Two ways to build a hash.** SHA-2, like MD5 and SHA-1 before it, is a Merkle-Damgård chain. A compression function $f:\{0,1\}^n\times\{0,1\}^b\to\{0,1\}^n$ is applied block by block, $h_i = f(h_{i-1}, m_i)$, from a fixed initial value $h_0$, after padding the message to a multiple of $b$ bits with its length appended; the digest is the last chaining value. SHA-256 has $n = 256$ and $b = 512$. If $f$ is collision resistant, so is the whole hash. The digest, however, is the complete internal state. An attacker holding $H(m)$, and knowing how long $m$ was, can carry on the chain and obtain $H(m \,\|\, \mathrm{pad} \,\|\, m')$ while $m$ itself stays unknown. This length extension is harmless for plain hashing and breaks the naive MAC $H(k\|m)$, which is why [HMAC](/macs-and-hmac#hmac) wraps the hash twice:

$$
\begin{aligned}
\mathrm{HMAC}_k(m) = H\big(&(k\oplus\mathrm{opad}) \,\|\\
&H((k\oplus\mathrm{ipad})\|m)\big).
\end{aligned}
$$

The outer hash hides the inner chaining value.

SHA-3, standardised in 2015, is a sponge (Figure 2). Its 1600-bit state starts at zero and is split into a rate of $r$ bits and a capacity of $c$ bits. Absorbing XORs each $r$-bit message block into the rate part and then applies the public permutation $P$, called Keccak-$f$. Squeezing reads the rate part as output and applies $P$ before each further block. The capacity is never output, so the digest reveals only part of the state and an attacker cannot resume the computation from it. Brute force against the hidden $c$ bits takes about $2^{c/2}$ work, and the collision resistance of a sponge with $n$ output bits is about $2^{\min(c,n)/2}$. For SHA3-256, with $c = 512$, the minimum is the 256-bit output, which gives the same 128-bit collision strength as SHA-256.

![Two horizontal lines carry the state, the rate r on top and the capacity c below. Message blocks m1 and m2 are XORed into the rate before each box P, which spans both lines. Then output blocks z1, z2 and z3 are read upward from the rate with a P box between reads. Text below says the capacity is never output and never XORed with input, and that generic attacks on it give about c/2 bits of security.](figures/sponge.svg)

*Figure 2. A sponge absorbs input and squeezes output only through the rate; the capacity stays hidden.*

Because a sponge can keep squeezing, it gives extendable-output functions (XOFs), hashes whose output length is a parameter: SHAKE128 with capacity 256 and SHAKE256 with capacity 512 ([SHAKE and KMAC](/sha-2-sha-3-and-modern-hashes#xof)). They matter for the post-quantum standards. The lattice-based standards ML-KEM (key exchange) and ML-DSA (signatures), which this series reaches later, store a 32-byte seed and regenerate their large public matrix from it by squeezing SHAKE128, and SHAKE256 plays two further roles: it is the pseudorandom function that draws the secret values, and it hashes the challenges. The functions these standards call XOF, PRF, H and G are all sponges, kept apart by domain separation. Keyed hashing is simpler with a sponge as well: the plain form $H(k\|m)$, broken for SHA-2, is safe for SHA-3, and KMAC is built that way, with its own domain separation.

<details><summary>Full program: HMAC from its formula, and SHAKE128 as an XOF</summary>

```python title="hmac_shake.py"
# HMAC from its formula and SHAKE128 as an extendable-output function, checked
# against Python's hashlib and hmac. For learning only.
import hashlib
import hmac

def my_hmac(key, msg, H=hashlib.sha256, B=64):
    key = key.ljust(B, b"\0")         # keys up to B bytes are padded with zeros
    inner = H(bytes(k ^ 0x36 for k in key) + msg).digest()
    return H(bytes(k ^ 0x5C for k in key) + inner).hexdigest()

key, msg = b"\x0b" * 20, b"Hi There"  # RFC 4231, test case 1
rfc = "b0344c61d8db38535ca8afceaf0bf12b881dc200c9833da726e9376c2e32cff7"
print("HMAC-SHA-256 matches RFC 4231 and the hmac module:",
      my_hmac(key, msg) == rfc == hmac.new(key, msg, hashlib.sha256).hexdigest())

seed = bytes(range(32))               # a 32-byte seed, as lattice schemes store
short = hashlib.shake_128(seed).digest(16)
long = hashlib.shake_128(seed).digest(840)
print(f"SHAKE128: {len(long)} bytes from a {len(seed)}-byte seed; first 16 agree:",
      long[:16] == short)
print("first bytes:", long[:8].hex(), "| SHA3-256 of the seed:", hashlib.sha3_256(seed).hexdigest()[:16])
```

```text id="hmac-shake-out"
HMAC-SHA-256 matches RFC 4231 and the hmac module: True
SHAKE128: 840 bytes from a 32-byte seed; first 16 agree: True
first bytes: 066a361dc675f856 | SHA3-256 of the seed: 050a48733bd5c275
```

</details>

> [!DEEPER] Going deeper
> The estimate $\sqrt2 \cdot 2^{n/2}$ comes from setting an expected count to 1, which is a rough rule. The exact calculation says that $q$ hashes avoid every collision with probability close to $e^{-q^2/2^{n+1}}$. That probability falls to one half at $q = \sqrt{2\ln 2}\cdot 2^{n/2} \approx 1.18 \cdot 2^{n/2}$, the median, and the mean number of hashes is $\sqrt{\pi/2}\cdot 2^{n/2} \approx 1.25 \cdot 2^{n/2}$. In the XOF program, the 840 bytes are five squeezes: SHAKE128's rate is $1600 - 256 = 1344$ bits, or 168 bytes per call of the permutation, and asking for 16 bytes or 840 bytes from the same seed gives outputs that agree on the first 16.

<Quiz id="q2" />

## Grover against a key {#key-search}

Key recovery from a known plaintext-ciphertext pair $(m, c)$ is a search. Define $f(k) = 1$ if $E_k(m) = c$ and $f(k) = 0$ otherwise; the search space has $N = 2^\kappa$ keys, and the goal is the key with $f(k) = 1$. One pair may not single it out. When block and key are both 128 bits, each wrong key maps $m$ to $c$ with probability $2^{-128}$, so about one of the $2^{128} - 1$ wrong keys is expected to pass. A second pair removes such keys almost surely, since a wrong key would then have to match 256 bits. The toy cipher in the next section, with 12-bit keys and 8-bit blocks, shows the effect at small scale: 20 keys fit one pair and only the true key fits both.

A classical search tries keys until one passes, about $2^{\kappa-1}$ evaluations on average. Grover's algorithm evaluates $f$ in superposition and needs about

$$
\frac{\pi}{4}\sqrt N = \frac{\pi}{4}\, 2^{\kappa/2}
$$

evaluations. A hash preimage is the same kind of search, with $f(x) = 1$ when $H(x) = y$, and costs about $2^{n/2}$ quantum evaluations where a classical search needs $2^n$. This is the source of a common claim that a quantum computer halves every security level, taking AES-128 to 64 bits and SHA-256 preimages to 128 bits. The exponents are roughly right in principle. In practice the claim is badly wrong, for the reasons in the next two sections.

## The cost that does not parallelise {#parallel}

Classical key search is embarrassingly parallel: $p$ machines that share out the keys finish in time $N/p$, and the total work stays $N$. Grover's search can be split too. Give each of $p$ quantum machines a piece of $N/p$ keys and let it search its piece. The time becomes

$$
T_p = \frac{\pi}{4}\sqrt{\frac{N}{p}} = \frac{T_1}{\sqrt p},
$$

and the evaluations summed over all machines are $p\,T_p = \frac{\pi}{4}\sqrt{pN}$, which grow with $p$. A speed-up by a factor $s$ requires $p = s^2$ machines, and their combined effort is $s$ times that of a single search. A speed-up of 1000 takes a million machines and a thousand times the work.

The program runs both versions on a toy cipher: one machine searching all $2^{12}$ keys, and 4 machines each searching a quarter of them. Only the machine whose piece holds the key can succeed, so the program simulates that one.

```python title="grover_split.py"
# Grover key search on a toy cipher with 12-bit keys and 8-bit blocks, whole
# and split over 4 machines. For learning only; real systems use vetted libraries.
import hashlib
import numpy as np

def enc(key, m):                      # toy keyed function: one byte out
    return hashlib.sha256(key.to_bytes(2, "big") + bytes([m])).digest()[0]

N, secret = 2 ** 12, 0x9C4
pairs = [(m, enc(secret, m)) for m in (0x41, 0x42)]          # known (m, c)
one = [k for k in range(N) if enc(k, pairs[0][0]) == pairs[0][1]]
two = [k for k in one if enc(k, pairs[1][0]) == pairs[1][1]]
print(f"keys fitting one pair: {len(one)}, fitting both: {len(two)}")

def grover(keys):                     # search a list of keys, return (calls, P)
    sign = np.array([-1.0 if k in two else 1.0 for k in keys])
    calls = int(np.pi / 4 * np.sqrt(len(keys)))
    psi = np.full(len(keys), 1 / np.sqrt(len(keys)))
    for _ in range(calls):
        psi = sign * psi              # oracle: flip the sign of the right key
        psi = 2 * psi.mean() - psi    # diffusion: inversion about the mean
    return calls, float(np.sum(psi[sign < 0] ** 2))

print("one machine:  calls %d, P(success) %.4f" % grover(range(N)))
p = 4
lo = secret - secret % (N // p)         # the machine whose piece holds the key
piece = range(lo, lo + N // p)
c, prob = grover(piece)
print(f"{p} machines: calls {c} each, {p * c} in total, P(success) {prob:.4f}")
```

```text id="grover-split-out"
keys fitting one pair: 20, fitting both: 1
one machine:  calls 50, P(success) 0.9999
4 machines: calls 25 each, 100 in total, P(success) 0.9995
```

Four machines halve the time, 25 calls instead of 50, and double the total, 100 calls instead of 50. Zalka proved in 1999 that no way of distributing Grover's search does better than this square-root trade.

The reason is that Grover's iterations form a chain, each acting on the state the previous one produced. For AES-128 the chain is about $2^{64}$ AES evaluations long, each a reversible circuit a few thousand layers of quantum gates deep, all run one after another on error-corrected qubits. A classical attacker's $2^{128}$ evaluations, by contrast, can run side by side on any number of chips. The "64-bit security" of AES-128 under Grover is a count of sequential steps, a much harder budget to meet than 64 bits of classical work.

<Quiz id="q3" />

## Realistic circuit costs and MAXDEPTH {#maxdepth}

Pricing the attack needs the oracle as a circuit. Jaques, Naehrig, Roetteler and Virdia (EUROCRYPT 2020) built reversible AES circuits from Toffoli-type quantum gates and counted them. One AES-128 oracle call needs 1665 to 3329 qubits and roughly $4.5\times10^5$ to $8.9\times10^5$ gates, about $2^{19}$ to $2^{20}$, depending on whether it checks one known pair or two. Every one of these is a fault-tolerant logical gate, and Toffoli gates are especially costly on error-corrected hardware, so a quantum AES evaluation costs many times what the same evaluation costs on a classical chip.

Time is the second limit. NIST's evaluation criteria define MAXDEPTH, the largest number of layers of quantum gates an attacker could run in sequence, and suggest three values:

| MAXDEPTH | Where the value comes from |
|---|---|
| $2^{40}$ | quantum gates that envisaged quantum architectures could perform serially in about a year |
| $2^{64}$ | logic gates that current classical computers can perform serially in about a decade |
| $2^{96}$ | quantum gates that atomic-scale qubits switching at the speed of light could perform in about a millennium |

Now let a full Grover search need depth $D_{\mathrm{full}}$ and $G_{\mathrm{full}}$ quantum gates, and let the limit be $D < D_{\mathrm{full}}$. Split the keys into $p$ pieces. A piece of size $N/p$ needs $1/\sqrt p$ of the iterations, so its depth is $D_{\mathrm{full}}/\sqrt p$, and setting that equal to $D$ gives

$$
p = \left(\frac{D_{\mathrm{full}}}{D}\right)^2 .
$$

Each piece also uses $1/\sqrt p$ of the gates, so the gate count of all $p$ pieces together is

$$
\begin{aligned}
p \cdot \frac{G_{\mathrm{full}}}{\sqrt p} &= \sqrt p\; G_{\mathrm{full}}\\
&= \frac{G_{\mathrm{full}}\, D_{\mathrm{full}}}{D}
\end{aligned}
$$

If $D \ge D_{\mathrm{full}}$ the limit does not bind, and the cost is the plain full search. The product $G_{\mathrm{full}} D_{\mathrm{full}}$ is a property of the cipher, which is why NIST writes the cost in quantum gates as a number divided by MAXDEPTH. Its estimates, fitted to the full-search totals of circuits like those above, are $2^{157}/\mathrm{MAXDEPTH}$ gates for AES-128, $2^{221}/\mathrm{MAXDEPTH}$ for AES-192 and $2^{285}/\mathrm{MAXDEPTH}$ for AES-256. For comparison, the classical attack on AES-128 is $2^{128}$ evaluations of about $2^{15}$ gates each, or $2^{143}$ classical gates.

For AES-128 the three suggested depths give:

- MAXDEPTH $= 2^{40}$: $2^{157}/2^{40} = 2^{117}$ quantum gates;
- MAXDEPTH $= 2^{64}$: $2^{157}/2^{64} = 2^{93}$ quantum gates;
- MAXDEPTH $= 2^{96}$: the formula would give $2^{61}$, but a single unsplit search needs a depth of only about $2^{75}$, which already fits under the limit, so the cost is that of the full search, about $2^{83}$ quantum gates.

At the tightest limit the attacker needs about $(2^{75}/2^{40})^2 = 2^{70}$ separate searches running side by side. Figure 3 plots the whole curve. Under realistic limits the attack costs $2^{93}$ to $2^{117}$ quantum gates, beyond any machine anyone has proposed. The same rule gives $2^{221}$ gates for AES-256 at MAXDEPTH $2^{64}$, which is why AES-256 is preferred when a key must keep data secret for decades.

![A plot of log base 2 of total quantum gates against log base 2 of MAXDEPTH. The cost line falls with slope minus one through 2^117 at MAXDEPTH 2^40 and 2^93 at 2^64, until it meets a floor of 2^83 at a depth of about 2^75; from there the cost stays at 2^83, including at 2^96. A dashed line near the top marks classical key search at 2^143 gates.](figures/maxdepth-cost.svg)

*Figure 3. AES-128 key search under a depth limit: $2^{157}/\mathrm{MAXDEPTH}$ quantum gates until the unsplit search fits, then about $2^{83}$.*

> [!WARNING]
> "Grover halves AES-128 to 64 bits, so it is broken" is the most common misreading. The 64 counts oracle calls that must run one after another on fault-tolerant hardware, each call a deep circuit, and spreading them over machines multiplies the total work as derived above. The realistic price is $2^{93}$ quantum gates or more.

<Quiz id="q4" />

## The five NIST security categories {#categories}

Counting quantum gates invites endless argument about cost models: which gates, how much error-correction overhead, how much depth. In its post-quantum process NIST sidestepped the argument by asking that attacking each proposal cost no less than one of five reference attacks, under every plausible cost model. Whatever model a reader prefers, it then applies to the scheme and to the reference alike.

| Level | The scheme must be as hard as | Cost in logic gates | Cost in quantum gates |
|---|---|---|---|
| 1 | recovering an AES-128 key | $2^{143}$ | $2^{157}/\mathrm{MAXDEPTH}$ |
| 2 | finding a SHA-256 collision | $2^{146}$ | none listed |
| 3 | recovering an AES-192 key | $2^{207}$ | $2^{221}/\mathrm{MAXDEPTH}$ |
| 4 | finding a SHA-384 collision | $2^{210}$ | none listed |
| 5 | recovering an AES-256 key | $2^{272}$ | $2^{285}/\mathrm{MAXDEPTH}$ |

These counts come from NIST's 2022 call for additional signature schemes and were current in December 2026; NIST may revise them. The quantum column is empty for levels 2 and 4, since no quantum algorithm gives a useful improvement on collision search; the [next section](#collisions) explains why. The levels are also unevenly spaced: the gap between levels 1 and 2 is a handful of bits, and so is the gap between 3 and 4. Collision search is a different kind of problem with a different memory profile, and including it gives hash-based signature schemes a natural reference point.

Papers and standards quote the category as a "NIST level". Most parameter sets sit at levels 1, 3 and 5, and hash-based signatures sometimes use 2 or 4. The three ML-KEM parameter sets aim at category 1 (ML-KEM-512), category 3 (ML-KEM-768) and category 5 (ML-KEM-1024); the ML-DSA sets aim at 2 (ML-DSA-44), 3 (ML-DSA-65) and 5 (ML-DSA-87). Category 1 then means that breaking the scheme is no easier than recovering an AES-128 key, by any measure of cost.

> [!DEEPER] Going deeper
> ML-DSA-44 falls to category 1 when the random source that produces its seed offers less than 192 bits of security strength. Lattice papers often quote "core-SVP" hardness, for example $2^{118}$ classical and $2^{107}$ quantum for Kyber-512, the design that became ML-KEM-512. These look smaller than the $2^{143}$ and $2^{157}/\mathrm{MAXDEPTH}$ of category 1, but core-SVP is a deliberately conservative model that counts only the core of a lattice sieve and leaves out the rest of the attack and its memory. Comparing a core-SVP number with a gate count mixes two cost models; a fair comparison uses the same model on both sides.

**Problem.** A paper claims a quantum attack on ML-KEM-512 that uses $2^{130}$ quantum gates with depth $2^{50}$. Does it push ML-KEM-512 below category 1?

> [!SOLUTION] Show solution
> 1. The attack runs within a depth of $2^{50}$, so compare it with the category 1 reference at MAXDEPTH $= 2^{50}$:
>    $$
>    \frac{2^{157}}{2^{50}} = 2^{107} \text{ gates.}
>    $$
> 2. The attack needs $2^{130}$ quantum gates, which is $2^{23}$ times more than AES-128 key search at the same depth, so by this measure ML-KEM-512 stays in category 1.
> 3. Before accepting either number, check that the paper counts quantum gates the way NIST's AES figures do: the same gate set, the same treatment of error correction and memory. A difference in cost model can move a figure by many bits, which is exactly the problem the categories were designed to avoid.

<Quiz id="q5" />

## Collisions and quantum computers {#collisions}

Brassard, Høyer and Tapp (1998) gave a quantum collision algorithm, now called BHT, that uses about $2^{n/3}$ evaluations of the hash, against $2^{n/2}$ classically, and stores about $2^{n/3}$ values. It combines a table with Grover's search. First hash $t$ chosen inputs and store the digests. Then use Grover to look for a new input $x$ whose digest is in the table: $f(x) = 1$ if $H(x)$ equals a stored digest and $x$ is not itself stored. A random input is marked with probability about $t/2^n$, so about $t$ of the $2^n$ inputs are marked and Grover needs about $\sqrt{2^n/t}$ calls. The total cost is $t + \sqrt{2^n/t}$, and the two terms balance when

$$
t = \sqrt{\frac{2^n}{t}} \;\Longrightarrow\; t^3 = 2^n \;\Longrightarrow\; t = 2^{n/3}.
$$

The total is then about $2 \cdot 2^{n/3}$; the exact minimum is slightly lower, with the same exponent. For SHA-256 that is about $2^{85.3}$ evaluations, well below $2^{128}$.

The catch is in the oracle. Every Grover step must look up $H(x)$ in a table of $2^{n/3}$ entries while $x$ is in superposition, which needs quantum random-access memory (qRAM) that answers each query at unit cost. Nobody knows how to build that. A realistic circuit has to touch the whole table on every lookup, at least $2^{n/3}$ quantum gates per query, and that erases the advantage.

Classical machines do better under the same accounting. Bernstein pointed out in 2009 that the parallel collision search of van Oorschot and Wiener, run on $2^{n/3}$ cheap processors with almost no memory, finds a collision in time $2^{n/6}$ with total work $2^{n/2}$. Once memory and hardware are counted honestly, that is cheaper than BHT. Researchers and NIST have therefore concluded that a quantum computer would not meaningfully speed up the search for collisions. A SHA-256 collision still costs about $2^{128}$, and that is why collision search on SHA-256 serves as the reference for category 2.

<Quiz id="q6" />

## Attacks that need superposition access {#superposition-access}

Two attack models must be kept apart. In the **Q1 model** the attacker owns a quantum computer but talks to the honest system classically, sending ordinary messages and receiving ordinary replies. Grover's key search belongs here: it runs offline on pairs the attacker has collected. In the **Q2 model** the attacker may query the keyed primitive itself in superposition:

$$
\sum_x \alpha_x |x\rangle|0\rangle \;\longmapsto\; \sum_x \alpha_x |x\rangle|E_k(x)\rangle .
$$

Under Q2 some ciphers collapse. The Even-Mansour cipher (Figure 4) builds a block cipher from one public permutation $P$ and two keys,

$$
E_{k_1,k_2}(x) = P(x \oplus k_1) \oplus k_2 ,
$$

and against classical attackers it comes with a proof that about $2^{n/2}$ queries are needed to break it. Kuwakado and Morii observed in 2012 that the function $g(x) = E(x) \oplus P(x)$ satisfies

$$
\begin{aligned}
g(x \oplus k_1) &= P(x) \oplus k_2 \oplus P(x \oplus k_1)\\
&= g(x),
\end{aligned}
$$

so $k_1$ is a hidden XOR period, the exact structure that [Simon's algorithm](/deutsch-jozsa-and-simon#simon) finds with $O(n)$ queries. The attacker can evaluate $P$ alone, so one superposition query to $E$ gives one query to $g$. Once $k_1$ is known, a single ordinary query gives $k_2 = E(0) \oplus P(k_1)$.

![Top row: x is XORed with the key k1, passes through the public permutation P, and is XORed with the key k2 to give E(x), marked keyed. Bottom row: x passes through P alone to give P(x), marked public. Text below: g(x) = E(x) XOR P(x) gives g(x XOR k1) = g(x), so k1 is a hidden XOR period of g.](figures/even-mansour.svg)

*Figure 4. Even-Mansour and the function g that hides the first key as a period.*

The program attacks an 8-bit Even-Mansour cipher. It checks the period, computes the distribution of Simon's measurement outcomes with the Born rule, and samples outcomes until only one candidate period fits them all. A real attack solves a linear system over $\mathbb{F}_2$ instead of testing every candidate.

```python title="em_simon.py"
# Simon's algorithm against an 8-bit Even-Mansour cipher queried in
# superposition (the Q2 model). For learning only; real systems use vetted libraries.
import random
import numpy as np

n, N = 8, 256
P = list(range(N))
random.Random(2026).shuffle(P)        # the public permutation
k1, k2 = 0xB5, 0x3C                   # the secret keys
E = [P[x ^ k1] ^ k2 for x in range(N)]
g = np.array([E[x] ^ P[x] for x in range(N)])
print("g(x ^ k1) == g(x) for every x:", all(g[x ^ k1] == g[x] for x in range(N)))

dot = lambda a, b: bin(a & b).count("1") % 2
H = np.array([[(-1) ** dot(x, y) for x in range(N)] for y in range(N)]) / N
prob = sum((H @ (g == z)) ** 2 for z in set(g.tolist()))   # Born rule over y
ys = np.flatnonzero(prob > 1e-12)
print(f"outcomes y with P > 0: {len(ys)}, all with y.k1 = 0:", all(dot(y, k1) == 0 for y in ys))

rng, seen, cands = np.random.default_rng(7), [], list(range(1, N))
while len(cands) > 1:                 # one superposition query per sample
    seen.append(int(rng.choice(N, p=prob)))
    cands = [s for s in cands if dot(s, seen[-1]) == 0]
print(f"queries: {len(seen)}, k1 = {cands[0]:#04x}, k2 = {E[0] ^ P[cands[0]]:#04x}")
```

```text id="em-simon-out"
g(x ^ k1) == g(x) for every x: True
outcomes y with P > 0: 128, all with y.k1 = 0: True
queries: 12, k1 = 0xb5, k2 = 0x3c
```

Only the 128 outcomes orthogonal to $k_1$ ever appear, and 12 superposition queries recover both keys of a cipher that classically needs about $2^{n/2}$ queries. Kaplan, Leurent, Leverrier and Naya-Plasencia (CRYPTO 2016) extended the idea to the CBC-MAC family, to GMAC and to several authenticated-encryption modes. None of this threatens deployed systems. The attack works only if the target applies its secret-keyed cipher to a quantum state that the attacker supplies, and no deployed system does that: its inputs arrive over wires and radio as classical bits.

Q2 should also be kept apart from the quantum random oracle model (QROM) used in post-quantum security proofs. There the function queried in superposition is a public hash, which anyone with a quantum computer can evaluate on their own machine, so allowing such queries is simply realistic. Q2 asks for much more: superposition access to a secret-keyed primitive held by someone else.

<Quiz id="q7" />

## What to use {#what-to-use}

| Job | Common choice now | Best quantum attack | Recommended |
|---|---|---|---|
| Encrypting data | AES-128-GCM | Grover: depth $2^{64}$, at least $2^{93}$ quantum gates | move to AES-256-GCM |
| Collision-resistant hashing | SHA-256 | nothing better than the classical birthday search | keep SHA-256, or use SHA3-256 |
| Preimage-resistant hashing | SHA-256 | Grover: depth $2^{128}$ | keep SHA-256; SHA-384 adds margin |
| Message authentication | HMAC-SHA-256 | Grover on the key | keep it, or use KMAC256 |
| XOF and PRF in lattice schemes | SHAKE128 and SHAKE256 | Grover on the seed | keep them |
| Deriving keys | HKDF-SHA-256 | Grover on the input secret | HKDF with SHA-256 or SHA-384 |

Nothing needs replacing, and the few parameters that double cost almost nothing. The strictest guidance comes from the NSA's Commercial National Security Algorithm Suite 2.0 (CNSA 2.0), published in September 2022 and the basis of many government procurement rules as of December 2026. It mandates AES with 256-bit keys, SHA-384 or SHA-512 for hashing, and 256-bit secrets for symmetric keys. The price is small. AES-256 runs 14 rounds where AES-128 runs 10, a ratio of $14/10 = 1.4$, so at most 40% more work per block. Depending on the processor, SHA-384 and SHA-512 can run either faster or slower than SHA-256.

Every symmetric primitive therefore survives a quantum computer with at most a change of parameters. The damage is in the public-key layer, where Shor's algorithm turns a problem that needed about $2^{128}$ classical work into a polynomial-time calculation and the repair needs new mathematics. The rest of this series uses AES, SHA-3 and SHAKE as trusted components while it builds that mathematics, beginning in the next chapter with the [harvest-now, decrypt-later threat](/harvest-now-decrypt-later) that sets the deadline.

<Quiz id="q8" />

## Sources {#sources}

- NIST, FIPS 197, "Advanced Encryption Standard (AES)", November 2001, updated May 2023.
- NIST, FIPS 180-4, "Secure Hash Standard (SHS)", August 2015.
- NIST, FIPS 202, "SHA-3 Standard: Permutation-Based Hash and Extendable-Output Functions", August 2015.
- NIST, FIPS 198-1, "The Keyed-Hash Message Authentication Code (HMAC)", July 2008; NIST SP 800-185, "SHA-3 Derived Functions", December 2016.
- NIST, FIPS 203, "Module-Lattice-Based Key-Encapsulation Mechanism Standard", and FIPS 204, "Module-Lattice-Based Digital Signature Standard", August 2024.
- L. K. Grover, "A fast quantum mechanical algorithm for database search", STOC 1996.
- C. Zalka, "Grover's quantum searching algorithm is optimal", Physical Review A 60, 1999.
- S. Jaques, M. Naehrig, M. Roetteler and F. Virdia, "Implementing Grover oracles for quantum key search on AES and LowMC", EUROCRYPT 2020.
- NIST, "Call for Additional Digital Signature Schemes for the Post-Quantum Cryptography Standardization Process", September 2022, Section 4.A.
- G. Brassard, P. Høyer and A. Tapp, "Quantum cryptanalysis of hash and claw-free functions", LATIN 1998.
- D. J. Bernstein, "Cost analysis of hash collisions: Will quantum computers make SHARCS obsolete?", SHARCS 2009; P. C. van Oorschot and M. J. Wiener, "Parallel collision search with cryptanalytic applications", Journal of Cryptology 12, 1999.
- S. Even and Y. Mansour, "A construction of a cipher from a single pseudorandom permutation", Journal of Cryptology 10, 1997.
- H. Kuwakado and M. Morii, "Security on the quantum-type Even-Mansour cipher", ISITA 2012.
- M. Kaplan, G. Leurent, A. Leverrier and M. Naya-Plasencia, "Breaking symmetric cryptosystems using quantum period finding", CRYPTO 2016.
- NSA, "Announcing the Commercial National Security Algorithm Suite 2.0", September 2022.
