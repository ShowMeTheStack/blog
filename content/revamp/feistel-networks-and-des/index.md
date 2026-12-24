---
title: "Feistel Networks and DES: Rounds, Luby-Rackoff, Meet-in-the-Middle and Triple DES"
slug: "feistel-networks-and-des"
date: "2026-12-24"
updated: "2026-12-24"
description: "How a Feistel network turns any round function into an invertible cipher, how many rounds make it a pseudorandom permutation, and DES as the case study: its round function and S-boxes, the key searches that ended it, and why double DES fails where triple DES works."
tags: [cryptography, block-ciphers, feistel-network, des, luby-rackoff, meet-in-the-middle, triple-des]
series: "cryptography"
series_order: 18
teaches: [feistel-network, feistel-decryption, luby-rackoff, unbalanced-feistel, generalised-feistel, even-mansour, arx-ciphers, feistel-vs-spn, des-structure, des-round-function, des-key-schedule, des-weak-keys, des-complementation, des-key-search, meet-in-the-middle, triple-des]
mentions: [substitution-permutation-network, pseudorandom-permutation, pseudorandom-function, differential-cryptanalysis, format-preserving-encryption, lai-massey, kerckhoffs-principle, aes]
prerequisites: [block-ciphers-and-spn]
merged_from: []
---

For more than twenty years the Data Encryption Standard protected bank transfers, cash-machine PINs and government files, and the design idea at its heart, the Feistel network, is still inside ciphers in use today. A Feistel network builds an invertible cipher from a round function that does not have to be invertible at all. This chapter shows why that works, how many rounds the construction needs before it is provably a pseudorandom permutation, and how it compares with the substitution-permutation networks of [the previous chapter](/block-ciphers-and-spn).

The second half studies DES: its round function and S-boxes, the key searches that ended it, and the double and triple encryption built to extend its life. The Python programs are small models written for learning; real systems should use a vetted cryptographic library.

## The Feistel construction {#feistel}

Horst Feistel and his colleagues at IBM developed the construction in the early 1970s, and Feistel described it for a general audience in Scientific American in 1973. Its appeal is a single property: the round function never has to be run backwards. A substitution-permutation network decrypts by inverting every S-box and every mixing layer, so each of them must be a bijection. A Feistel network only ever evaluates its round function in the forward direction, so the designer may use any function at all. That freedom made it the dominant design for decades, from DES (1977) through Blowfish (1993) to Camellia (2000).

There are two good reasons to study it today. Many deployed ciphers are Feistel networks, and the structure comes with a clean theorem, due to Luby and Rackoff, that proves the structure itself sound whenever its round functions are good.

> [!DEFINITION] Feistel network
> A block of $2w$ bits is split into a left half $L_0$ and a right half $R_0$ of $w$ bits each. Round $i$, for $i = 1, \dots, r$, uses a round key $k_i$ and a round function $F_i$ that maps a $w$-bit half and a key to $w$ bits:
>
> $$
> \begin{aligned}
> L_i &= R_{i-1},\\
> R_i &= L_{i-1} \oplus F_i(R_{i-1}, k_i).
> \end{aligned}
> $$
>
> After the last round the halves are swapped once more, so the ciphertext is $(R_r, L_r)$. The network is **balanced** because the two halves have the same size.

In words: the right half passes through the round untouched and becomes the next left half, and the left half is masked with a value computed from the right half and the key. Only half of the block changes in each round. This is the source of the construction's strength, since $F$ can be anything, and of a weakness, since an SPN rewrites the whole block in every round and a Feistel round rewrites only half of it. Feistel ciphers therefore use more rounds.

The final swap lets decryption reuse the encryption circuit unchanged, as the next section shows; leaving it out is a classic slip.

![Two columns carry the left and right halves down the page. In each round the right half feeds a box F that also takes the round key from above; the output of F is XORed into the left half, and the two halves cross over. After round 1 the boxes read L1 = R0 and R1. After round 2 the boxes read L2 and R2, and a last crossing labelled final swap gives the ciphertext R2, L2.](figures/feistel-round.svg)

*Figure 1. Two Feistel rounds. Each round computes $R_i = L_{i-1} \oplus F(R_{i-1}, k_i)$ and swaps the halves; a final swap gives the ciphertext.*

**A toy round by hand.** Take $w = 8$, so a block is two bytes, and the round function $F(R, k) = S(R \oplus k)$, where $S$ squares a byte and keeps the low 8 bits: $S(x) = x^2 \bmod 256$. This $S$ is many-to-one, because $x$ and $256 - x$ have the same square; for example `10` and `F0` (16 and 240 in decimal) both map to `00`. Start from $(L_0, R_0) = $ (`A3`, `5F`) with round key $k_1 = $ `C7`, all in hexadecimal.

1. The new left half is the old right half: $L_1 = R_0 = $ `5F`.
2. The input of $S$ is $R_0 \oplus k_1 = $ `5F` ⊕ `C7` = `98`, which is 152 in decimal.
3. $152^2 = 23104 = 90 \times 256 + 64$, so $S($`98`$) = 64 = $ `40`.
4. The new right half is $R_1 = L_0 \oplus$ `40` = `A3` ⊕ `40` = `E3`.

A second round with $k_2 = $ `1D` repeats the steps: $L_2 = $ `E3`, the input of $S$ is `E3` ⊕ `1D` = `FE` (254), and $254^2 = 64516 = 252 \times 256 + 4$, so $R_2 = $ `5F` ⊕ `04` = `5B`. After the final swap the ciphertext is (`5B`, `E3`).

<Quiz id="q1" />

## Decryption runs the same rounds with the keys reversed {#decryption}

The surprising fact about a Feistel network is that its inverse is itself, fed with the round keys in the opposite order.

> [!THEOREM] Feistel decryption
> Run the same $r$-round network on the ciphertext $(R_r, L_r)$ with round keys $k_r, k_{r-1}, \dots, k_1$ (and round functions $F_r, \dots, F_1$). The output is the plaintext $(L_0, R_0)$.

> [!PROOF]
> Look at one round of the decryption, entered with left half $R_i$ and right half $L_i$ and using key $k_i$. Its new left half is its old right half, $L_i$, which equals $R_{i-1}$ by the round equations. Write $y = F_i(R_{i-1}, k_i)$, so that $R_i = L_{i-1} \oplus y$. Because $L_i = R_{i-1}$, the decryption round computes the same $y = F_i(L_i, k_i)$, and its new right half is
>
> $$
> R_i \oplus y = (L_{i-1} \oplus y) \oplus y = L_{i-1}.
> $$
>
> So the decryption round maps $(R_i, L_i)$ to $(R_{i-1}, L_{i-1})$: it undoes encryption round $i$ and leaves the halves in the swapped order the next decryption round expects. After all $r$ rounds the state is $(R_0, L_0)$, and the final swap gives $(L_0, R_0)$.

Nothing in the proof asks $F$ to be invertible. $F$ is evaluated twice on the same input, once during encryption and once during decryption, and the two outputs cancel because $a \oplus b \oplus b = a$ for any bit strings. $F$ could be a hash function, a table of random numbers, or a function that sends half its inputs to zero.

Decrypt the toy ciphertext (`5B`, `E3`) with the keys in the order `1D`, `C7`. The first round gives left half `E3` and right half `5B` ⊕ $S($`E3` ⊕ `1D`$)$ = `5B` ⊕ `04` = `5F`. The second gives left half `5F` and right half `E3` ⊕ $S($`5F` ⊕ `C7`$)$ = `E3` ⊕ `40` = `A3`. The final swap returns (`A3`, `5F`), the plaintext.

![Two identical stacks of three round boxes. On the left, encryption takes L0, R0 through rounds with keys k1, k2, k3 and a swap of the halves, and outputs R3, L3. On the right, decryption takes R3, L3 through rounds with keys k3, k2, k1 and the same swap, and outputs L0, R0.](figures/enc-dec.svg)

*Figure 2. Encryption and decryption are the same network; only the order of the round keys changes.*

The program below encrypts the example with the squaring round function and with one made from SHA-256, decrypts both by running the same code with the keys reversed, and measures how far from invertible the squaring function is.

```python title="feistel.py"
# A toy Feistel cipher on 16-bit blocks (two 8-bit halves). For learning only;
# real systems use a vetted cryptographic library.
import hashlib

def f_square(r, k):                  # many-to-one: x and 256 - x have equal squares
    x = r ^ k
    return (x * x) % 256

def f_hash(r, k):                    # any function at all works, even a hash
    return hashlib.sha256(bytes([r, k])).digest()[0]

def feistel(left, right, keys, f):
    for k in keys:
        left, right = right, left ^ f(right, k)
    return right, left               # the final swap

keys = [0xC7, 0x1D]
for f in (f_square, f_hash):
    c = feistel(0xA3, 0x5F, keys, f)
    p = feistel(*c, keys[::-1], f)   # the same code, keys in reverse order
    print(f"{f.__name__}: (A3, 5F) -> ({c[0]:02X}, {c[1]:02X}) -> ({p[0]:02X}, {p[1]:02X})")
outputs = {f_square(x, 0) for x in range(256)}
blocks = {feistel(l, r, keys, f_square) for l in range(256) for r in range(256)}
print("f_square reaches", len(outputs), "of 256 values; the cipher reaches", len(blocks), "of 65536 blocks")
```

```text id="feistel-out"
f_square: (A3, 5F) -> (5B, E3) -> (A3, 5F)
f_hash: (A3, 5F) -> (EC, 94) -> (A3, 5F)
f_square reaches 44 of 256 values; the cipher reaches 65536 of 65536 blocks
```

The squaring function takes only 44 of its 256 possible values, so it loses most of the information in its input, yet the two-round cipher built on it sends the 65536 blocks to 65536 different ciphertexts. It is a permutation, as the theorem promises.

**Two consequences.** The first is about hardware. One circuit performs both encryption and decryption, and only the order in which the key schedule hands out round keys changes. On a smart card or any chip where silicon is scarce, that saves area compared with an SPN, which needs inverse S-boxes and an inverse mixing layer for decryption (the [hardware chapter on AES](/aes-inside-out#hardware) shows what those cost).

The second is about security. The Feistel skeleton guarantees invertibility and nothing more; every bit of security comes from the round function and the key schedule. A weak $F$ inside a Feistel frame gives a weak cipher. If $F(R, k) = R \oplus k$, for instance, every output bit is an XOR of plaintext bits and key bits, the whole cipher is affine, and one known plaintext-ciphertext pair is enough to decrypt everything else encrypted under the same key.

<Quiz id="q2" />

## How many rounds make a pseudorandom permutation {#luby-rackoff}

[The previous chapter](/block-ciphers-and-spn) defined the goal for a block cipher: under a random secret key it should be indistinguishable from a random permutation. A **pseudorandom permutation** (PRP) meets that goal against an attacker who may ask for encryptions of chosen plaintexts. A **strong PRP** meets it even when the attacker may also ask for decryptions of chosen ciphertexts. Luby and Rackoff answered the question of how many Feistel rounds turn good round functions into a good permutation.

> [!THEOREM] Luby-Rackoff (1988)
> Let $f_1, f_2, f_3$ be independent pseudorandom functions on $w$ bits. Used as the round functions of a Feistel network, in three rounds, they give a pseudorandom permutation on $2w$ bits. With four independent pseudorandom functions, the four-round network is a strong pseudorandom permutation.

So three rounds are enough against chosen-plaintext attacks and four against chosen-ciphertext attacks. The word *independent* matters. The theorem says nothing about a network that uses the same function in every round, and fewer rounds fail quickly. One round copies $R_0$ into the second half of its output, which a random permutation would almost never do. With two rounds, two plaintexts that share the same right half give outputs whose second halves differ by exactly the difference of the left halves.

> [!DEEPER] Going deeper: why three rounds hide the structure
> First replace each pseudorandom $f_i$ by a truly random function $h_i$; a hybrid argument bounds what this costs the attacker by the attacker's advantage against the PRFs. After round 1 the state is $(R, L \oplus h_1(R))$, and after round 2 it is $(L \oplus h_1(R),\; R \oplus h_2(L \oplus h_1(R)))$. The value $h_1(R)$ masks $L$, so for distinct queries the inputs to $h_2$ are distinct except with probability about $q^2 / 2^{w}$ for $q$ queries. Each distinct input gives an independent random output of $h_2$, which randomises the input of $h_3$ in the same way. Unless one of these unlikely collisions occurs, every output half the attacker sees is a fresh random string, which is also what a random permutation would show.

**Three rounds are not a strong PRP.** An attacker who can also decrypt needs only three questions. Write the three-round ciphertext as $(S, T) = (R_3, L_3)$.

1. Encrypt $(0^w, 0^w)$ and receive $(S, T)$.
2. Pick any $L^* \ne 0^w$, encrypt $(L^*, 0^w)$ and receive $(S^*, T^*)$.
3. Decrypt $(S^* \oplus L^*, T^*)$ and receive $(L', R')$.
4. Answer "Feistel" if $R' = T \oplus T^*$.

Why the test works: write $a = f_1(0^w)$. The second encryption reaches the state $R_1 = L^* \oplus a$, and the decryption query keeps $L_3 = T^*$, so $f_3$ sees the same input as before, while the extra $L^*$ cancels the $L^*$ in $R_1$. Running backwards therefore arrives at $R_1 = a$, the value of the first query, and the recovered right half is $R' = T^* \oplus f_2(a) = T^* \oplus T$. For a Feistel network the test passes with probability 1. For a random permutation $R'$ is close to a uniform $w$-bit string and passes with probability about $2^{-w}$.

The program runs the test against networks whose round functions are random tables on 8-bit halves, with fresh tables every trial, 2560 trials for three rounds and 2560 for four.

<details><summary>Full program: the three-query test against three and four rounds</summary>

```python title="lr3.py"
# The two-encryptions-one-decryption test on Feistel ciphers whose round
# functions are random tables on 8-bit halves. For learning only.
import random
rng = random.Random(2026)            # fixed seed: the same output every run
N = 256                              # 8-bit halves, 16-bit blocks

def make(rounds):
    fs = [[rng.randrange(N) for _ in range(N)] for _ in range(rounds)]
    def run(l, r, order):
        for f in order:
            l, r = r, l ^ f[r]
        return r, l                  # final swap: the output is (R, L)
    return (lambda l, r: run(l, r, fs)), (lambda l, r: run(l, r, fs[::-1]))

def test(enc, dec):
    s1, t1 = enc(0, 0)
    lstar = rng.randrange(1, N)
    s2, t2 = enc(lstar, 0)
    _, r = dec(s2 ^ lstar, t2)       # flip the first ciphertext half by L*
    return r == t1 ^ t2

TRIALS = 2560
for rounds in (3, 4):
    hits = sum(test(*make(rounds)) for _ in range(TRIALS))
    print(f"{rounds} rounds: test passed {hits} of {TRIALS} times")
```

</details>

```text id="lr3-out"
3 rounds: test passed 2560 of 2560 times
4 rounds: test passed 11 of 2560 times
```

With three rounds the test never misses. With four it passes 11 times in 2560, close to the $2560 / 2^8 = 10$ passes a random permutation would give. The fourth round puts a fresh random function between the attacker's two directions.

DES uses 16 rounds, four times the structural minimum. Its round functions are fixed, public functions keyed by a short round key, which is much less than the independent pseudorandom functions the theorem assumes, so the extra rounds are what give DES its real security margin.

<Quiz id="q3" />

## Variations on the Feistel idea {#variations}

**Unbalanced Feistel networks** split the block into halves of different sizes $w_L$ and $w_R$. In a *contracting* network the round function maps the larger half of $w_R$ bits to $w_L < w_R$ bits, which are combined into the smaller half. They appear in format-preserving encryption, where the plaintext is, say, a nine-digit number that must encrypt to another nine-digit number and the block size is not a power of two. The NIST methods FF1 and FF3-1 split the digits into halves of four and five digits and combine the round function's output by addition modulo a power of ten instead of XOR; decryption subtracts. The Luby-Rackoff analysis extends to these networks with modified bounds.

**Generalised Feistel networks** cut the block into $d > 2$ sub-blocks. In a Type-1 network each round applies $F$ to one sub-block, XORs the result into its neighbour and rotates all $d$ sub-blocks one place. In a Type-2 network ($d$ even) each round applies $d/2$ round functions in parallel, each one from a sub-block into its neighbour, and then rotates. Before each output bit is influenced by all input bits they need roughly $d$ times as many rounds as a two-branch network, but the round functions in one round run side by side.

**Hybrids** mix ideas. MARS, an AES finalist from IBM, wraps a Feistel-like core in unkeyed mixing layers in the SPN style. The Lai-Massey structure of IDEA feeds the difference between the halves into its round function and adds the output to each half, so the difference survives the round and decryption can recompute the same value; IDEA itself mixes XOR, addition and multiplication on 16-bit words. Hybrids are harder to analyse than either pure form.

**ARX designs** use only modular addition, rotation and XOR. [ChaCha20](/chacha20), the BLAKE hash functions and Threefish (the block cipher inside the Skein hash) are examples. With no S-box tables there are no secret-dependent memory lookups, so ARX code is fast in software and resists cache-timing attacks; the price is that security bounds are harder to prove, because there is no clean split into a confusion layer and a diffusion layer.

**The Even-Mansour cipher** is the simplest block cipher of all. Given a fixed public random permutation $P$ on $n$ bits and two keys,

$$
E(m) = P(m \oplus k_1) \oplus k_2 .
$$

In the ideal-permutation model, where the attacker can query $P$ and $P^{-1}$ but learns nothing else about them, this is a secure PRP until the attacker has made about $2^{n/2}$ queries, as Even and Mansour showed in 1991 (the journal version appeared in 1997). Iterating it with independent keys raises the bound, to about $2^{2n/3}$ queries for two rounds. Several lightweight ciphers are built on this key-alternating shape.

The table sets the two main templates side by side.

| Property | Feistel | SPN |
|---|---|---|
| What the round function must be | any function at all | bijective S-boxes and an invertible linear layer |
| Share of the block rewritten each round | one half | all of it |
| Decryption | the encryption circuit with keys in reverse | inverse S-boxes and inverse mixing |
| Work done side by side | little within a round | every S-box at once |
| Structural security proof | the Luby-Rackoff theorem | nothing as general |
| Well-known members | DES, Blowfish, Camellia | AES, PRESENT, GIFT |

An SPN tends to be faster in software, because each round works on the whole block, and a Feistel network is attractive in hardware, because decryption comes almost free. AES displaced DES for its larger block, its longer keys and its better speed in software. Reading the change as proof that SPNs are structurally stronger is a common mistake.

| Cipher | Year | Template | Rounds | Remark |
|---|---|---|---|---|
| DES | 1977 | Feistel | 16 | the first cipher standardised in public |
| IDEA | 1991 | Lai-Massey | | three different group operations |
| Blowfish | 1993 | Feistel | 16 | S-boxes computed from the key |
| CAST-128 | 1996 | Feistel | 16 | one of the ciphers of PGP |
| Serpent | 1998 | SPN | 32 | AES finalist with a large margin |
| Twofish | 1998 | Feistel | 16 | AES finalist, S-boxes computed from the key |
| Camellia | 2000 | Feistel | 18 or 24 | standardised in Japan and Europe |
| AES | 2001 | SPN | 10, 12 or 14 | today's standard block cipher |
| PRESENT | 2007 | SPN | 31 | for small devices |
| SIMON, SPECK | 2013 | Feistel, ARX | | NSA designs for small devices |

Virtually every practical block cipher is a Feistel network or an SPN.

<Quiz id="q4" />

## DES, the first public standard cipher {#des}

In 1977 the US National Bureau of Standards (NBS, today's NIST) published the Data Encryption Standard as FIPS PUB 46. It was the first block cipher standardised in public, and it was based on Lucifer, an IBM design with a 128-bit key. Two changes made during standardisation caused decades of suspicion: the key was cut to 56 bits, under pressure from the National Security Agency, and the NSA reworked the S-boxes without saying why. Many suspected a hidden backdoor. The section on [the S-boxes](#des-properties) shows that the truth was the reverse.

DES is a 16-round Feistel network on 64-bit blocks with 32-bit halves. Its key is stored as 64 bits, but every eighth bit is a parity bit (each key byte has odd parity), so only $64 - 8 = 56$ bits are secret. Treating a DES key as 64 bits of entropy is a common mistake.

Before the first round DES applies a fixed initial permutation IP to the 64 input bits, and after the last round and the swap it applies the inverse permutation IP$^{-1}$. Both are public and keyless, so an attacker can strip them off; they made it easier to load bytes into 1970s hardware and add no security. Cryptanalysis ignores them.

## Inside a DES round {#des-round}

The DES round function $F(R, k)$ takes the 32-bit right half and a 48-bit round key, in four steps (Figure 3).

1. **Expansion.** The permutation E stretches 32 bits to 48 by duplicating bits: the half is cut into eight groups of 4 bits, and each group borrows the neighbouring bit on each side, giving eight groups of 6.
2. **Key mixing.** The 48 bits are XORed with the round key.
3. **Substitution.** Eight S-boxes, $S_1$ to $S_8$, each map one 6-bit group to 4 bits, for 32 bits in all. This is the only nonlinear step of DES.
4. **Permutation.** A fixed bit permutation P spreads the 4 outputs of each S-box over different S-boxes of the next round.

![A vertical flow. The 32-bit right half enters the expansion E, which outputs 48 bits; these are XORed with the 48-bit round key coming in from the right. A bus splits the 48 bits into eight S-boxes S1 to S8, each taking 6 bits and giving 4. The 32 output bits pass through the permutation P to give the 32-bit output of F. A note says that only the S-boxes are nonlinear.](figures/des-f.svg)

*Figure 3. The DES round function: expand, mix in the key, substitute, permute.*

**Reading an S-box.** Each S-box is printed in the standard as a table of 4 rows and 16 columns. Of the six input bits, the first and the last together choose the row, and the four in between choose the column. For the input 011011 to $S_1$, the outer bits 0 and 1 give row 01, which is row 1, and the inner bits 1101 give column 13. The entry there is 5, so $S_1$ outputs 0101. Every row of every S-box is a permutation of the numbers 0 to 15, so each S-box sends its 64 inputs onto 16 outputs, four inputs per output. An S-box like that could never be used in an SPN, but a Feistel round has no need to invert it.

**The key schedule.** The permutation PC-1 drops the 8 parity bits and arranges the remaining 56 into two 28-bit registers $C$ and $D$. Before each round both registers rotate left, by one place in rounds 1, 2, 9 and 16 and by two places in the other twelve, and the selection PC-2 picks 48 of the 56 bits as that round's key. The rotations add up to $4 \times 1 + 12 \times 2 = 28$, a full turn, so after round 16 both registers are back where they started and decryption can produce the round keys in reverse order by rotating right.

The core of a DES implementation is short once the tables are in place. The full program below adds the tables and the key schedule, then checks itself against two published test vectors: the first block of the ECB example in FIPS 81 and the first entry of a known-answer table in NIST SP 800-17.

```python id="des-core"
def sbox(i, six):                    # outer two bits pick the row, inner four the column
    row = ((six >> 4) & 2) | (six & 1)
    return S[i][row][(six >> 1) & 0xF]


def f(r, k):                         # the DES round function on a 32-bit half
    x = permute(r, E, 32) ^ k        # expand 32 -> 48 bits, then mix in the key
    out = 0
    for i in range(8):               # eight S-boxes, 6 bits in, 4 bits out
        out = (out << 4) | sbox(i, (x >> (42 - 6 * i)) & 0x3F)
    return permute(out, P, 32)       # spread the 32 output bits


def des(block, key, decrypt=False):
    keys = round_keys(key)
    if decrypt:
        keys = keys[::-1]            # decryption: the same rounds, keys reversed
    x = permute(block, IP, 64)
    left, right = x >> 32, x & 0xFFFFFFFF
    for k in keys:                   # sixteen Feistel rounds
        left, right = right, left ^ f(right, k)
    return permute((right << 32) | left, FP, 64)       # final swap, then IP^-1
```

<details><summary>Full program: DES from the tables of the standard</summary>

```python title="des.py"
# DES written from the tables of FIPS 46-3, for learning only (real systems
# use a vetted library, and new systems do not use DES). Bits are numbered
# 1 to 64 from the left, as in the standard; a block is a Python int.

IP = [58, 50, 42, 34, 26, 18, 10, 2, 60, 52, 44, 36, 28, 20, 12, 4,
      62, 54, 46, 38, 30, 22, 14, 6, 64, 56, 48, 40, 32, 24, 16, 8,
      57, 49, 41, 33, 25, 17, 9, 1, 59, 51, 43, 35, 27, 19, 11, 3,
      61, 53, 45, 37, 29, 21, 13, 5, 63, 55, 47, 39, 31, 23, 15, 7]
FP = [IP.index(i) + 1 for i in range(1, 65)]          # the inverse of IP
E = [32, 1, 2, 3, 4, 5, 4, 5, 6, 7, 8, 9, 8, 9, 10, 11, 12, 13,
     12, 13, 14, 15, 16, 17, 16, 17, 18, 19, 20, 21, 20, 21, 22, 23, 24, 25,
     24, 25, 26, 27, 28, 29, 28, 29, 30, 31, 32, 1]
P = [16, 7, 20, 21, 29, 12, 28, 17, 1, 15, 23, 26, 5, 18, 31, 10,
     2, 8, 24, 14, 32, 27, 3, 9, 19, 13, 30, 6, 22, 11, 4, 25]
PC1 = [57, 49, 41, 33, 25, 17, 9, 1, 58, 50, 42, 34, 26, 18,
       10, 2, 59, 51, 43, 35, 27, 19, 11, 3, 60, 52, 44, 36,
       63, 55, 47, 39, 31, 23, 15, 7, 62, 54, 46, 38, 30, 22,
       14, 6, 61, 53, 45, 37, 29, 21, 13, 5, 28, 20, 12, 4]
PC2 = [14, 17, 11, 24, 1, 5, 3, 28, 15, 6, 21, 10, 23, 19, 12, 4,
       26, 8, 16, 7, 27, 20, 13, 2, 41, 52, 31, 37, 47, 55, 30, 40,
       51, 45, 33, 48, 44, 49, 39, 56, 34, 53, 46, 42, 50, 36, 29, 32]
SHIFTS = [1, 1, 2, 2, 2, 2, 2, 2, 1, 2, 2, 2, 2, 2, 2, 1]
S = [  # S[i][row][column], the eight S-boxes S1 to S8
    [[14, 4, 13, 1, 2, 15, 11, 8, 3, 10, 6, 12, 5, 9, 0, 7],
     [0, 15, 7, 4, 14, 2, 13, 1, 10, 6, 12, 11, 9, 5, 3, 8],
     [4, 1, 14, 8, 13, 6, 2, 11, 15, 12, 9, 7, 3, 10, 5, 0],
     [15, 12, 8, 2, 4, 9, 1, 7, 5, 11, 3, 14, 10, 0, 6, 13]],
    [[15, 1, 8, 14, 6, 11, 3, 4, 9, 7, 2, 13, 12, 0, 5, 10],
     [3, 13, 4, 7, 15, 2, 8, 14, 12, 0, 1, 10, 6, 9, 11, 5],
     [0, 14, 7, 11, 10, 4, 13, 1, 5, 8, 12, 6, 9, 3, 2, 15],
     [13, 8, 10, 1, 3, 15, 4, 2, 11, 6, 7, 12, 0, 5, 14, 9]],
    [[10, 0, 9, 14, 6, 3, 15, 5, 1, 13, 12, 7, 11, 4, 2, 8],
     [13, 7, 0, 9, 3, 4, 6, 10, 2, 8, 5, 14, 12, 11, 15, 1],
     [13, 6, 4, 9, 8, 15, 3, 0, 11, 1, 2, 12, 5, 10, 14, 7],
     [1, 10, 13, 0, 6, 9, 8, 7, 4, 15, 14, 3, 11, 5, 2, 12]],
    [[7, 13, 14, 3, 0, 6, 9, 10, 1, 2, 8, 5, 11, 12, 4, 15],
     [13, 8, 11, 5, 6, 15, 0, 3, 4, 7, 2, 12, 1, 10, 14, 9],
     [10, 6, 9, 0, 12, 11, 7, 13, 15, 1, 3, 14, 5, 2, 8, 4],
     [3, 15, 0, 6, 10, 1, 13, 8, 9, 4, 5, 11, 12, 7, 2, 14]],
    [[2, 12, 4, 1, 7, 10, 11, 6, 8, 5, 3, 15, 13, 0, 14, 9],
     [14, 11, 2, 12, 4, 7, 13, 1, 5, 0, 15, 10, 3, 9, 8, 6],
     [4, 2, 1, 11, 10, 13, 7, 8, 15, 9, 12, 5, 6, 3, 0, 14],
     [11, 8, 12, 7, 1, 14, 2, 13, 6, 15, 0, 9, 10, 4, 5, 3]],
    [[12, 1, 10, 15, 9, 2, 6, 8, 0, 13, 3, 4, 14, 7, 5, 11],
     [10, 15, 4, 2, 7, 12, 9, 5, 6, 1, 13, 14, 0, 11, 3, 8],
     [9, 14, 15, 5, 2, 8, 12, 3, 7, 0, 4, 10, 1, 13, 11, 6],
     [4, 3, 2, 12, 9, 5, 15, 10, 11, 14, 1, 7, 6, 0, 8, 13]],
    [[4, 11, 2, 14, 15, 0, 8, 13, 3, 12, 9, 7, 5, 10, 6, 1],
     [13, 0, 11, 7, 4, 9, 1, 10, 14, 3, 5, 12, 2, 15, 8, 6],
     [1, 4, 11, 13, 12, 3, 7, 14, 10, 15, 6, 8, 0, 5, 9, 2],
     [6, 11, 13, 8, 1, 4, 10, 7, 9, 5, 0, 15, 14, 2, 3, 12]],
    [[13, 2, 8, 4, 6, 15, 11, 1, 10, 9, 3, 14, 5, 0, 12, 7],
     [1, 15, 13, 8, 10, 3, 7, 4, 12, 5, 6, 11, 0, 14, 9, 2],
     [7, 11, 4, 1, 9, 12, 14, 2, 0, 6, 10, 13, 15, 3, 5, 8],
     [2, 1, 14, 7, 4, 10, 8, 13, 15, 12, 9, 0, 3, 5, 6, 11]]]


def permute(x, table, width):        # output bit i is input bit table[i]
    out = 0
    for pos in table:
        out = (out << 1) | ((x >> (width - pos)) & 1)
    return out


def round_keys(key):                 # sixteen 48-bit round keys from a 64-bit key
    cd = permute(key, PC1, 64)       # PC-1 drops the 8 parity bits: 56 bits left
    c, d = cd >> 28, cd & 0xFFFFFFF
    keys = []
    for s in SHIFTS:
        c = ((c << s) | (c >> (28 - s))) & 0xFFFFFFF
        d = ((d << s) | (d >> (28 - s))) & 0xFFFFFFF
        keys.append(permute((c << 28) | d, PC2, 56))
    return keys


def sbox(i, six):                    # outer two bits pick the row, inner four the column
    row = ((six >> 4) & 2) | (six & 1)
    return S[i][row][(six >> 1) & 0xF]


def f(r, k):                         # the DES round function on a 32-bit half
    x = permute(r, E, 32) ^ k        # expand 32 -> 48 bits, then mix in the key
    out = 0
    for i in range(8):               # eight S-boxes, 6 bits in, 4 bits out
        out = (out << 4) | sbox(i, (x >> (42 - 6 * i)) & 0x3F)
    return permute(out, P, 32)       # spread the 32 output bits


def des(block, key, decrypt=False):
    keys = round_keys(key)
    if decrypt:
        keys = keys[::-1]            # decryption: the same rounds, keys reversed
    x = permute(block, IP, 64)
    left, right = x >> 32, x & 0xFFFFFFFF
    for k in keys:                   # sixteen Feistel rounds
        left, right = right, left ^ f(right, k)
    return permute((right << 32) | left, FP, 64)       # final swap, then IP^-1


if __name__ == "__main__":
    vectors = [  # (key, plaintext, ciphertext) in hexadecimal
        ("0123456789ABCDEF", "4E6F772069732074", "3FA40E8A984D4815"),  # FIPS 81: "Now is t"
        ("0101010101010101", "8000000000000000", "95F8A5E5DD31D900"),  # SP 800-17, Table 1
    ]
    assert all(sorted(row) == list(range(16)) for box in S for row in box)
    for key, pt, ct in ([int(x, 16) for x in v] for v in vectors):
        c = des(pt, key)
        print(f"key {key:016X} pt {pt:016X} -> {c:016X}",
              "matches" if c == ct else "WRONG",
              "| decrypts back:", des(c, key, decrypt=True) == pt)
```

</details>

```text id="des-out"
key 0123456789ABCDEF pt 4E6F772069732074 -> 3FA40E8A984D4815 matches | decrypts back: True
key 0101010101010101 pt 8000000000000000 -> 95F8A5E5DD31D900 matches | decrypts back: True
```

Both vectors match, and decryption, which is the same loop with the sixteen round keys reversed, recovers both plaintexts.

## The S-boxes, weak keys and the complement property {#des-properties}

**What the S-boxes were hiding.** In 1990 Eli Biham and Adi Shamir published differential cryptanalysis, which follows how a difference between two plaintexts propagates through the rounds. It broke many DES-like ciphers, but DES held up remarkably well: their attack on the full 16 rounds needs $2^{47}$ chosen plaintexts, and S-boxes altered even slightly make DES much weaker. In 1994 Don Coppersmith of IBM explained why. The IBM designers had known the technique in the 1970s and chose the S-boxes to resist it, and at the NSA's request they kept it secret. The open literature caught up thirteen years after DES appeared. The secret tuning had strengthened the cipher, which is the opposite of the backdoor people feared.

**Weak and semi-weak keys.** Four DES keys are **weak**: their 16 round keys are all identical, because $C$ and $D$ are each all zeros or all ones and rotation does not change them. Reversing the order of identical round keys changes nothing, so for a weak key encryption equals decryption and $E_k(E_k(m)) = m$. Six more pairs, twelve keys, are **semi-weak**: for each pair, $E_{k_1}(E_{k_2}(m)) = m$. That makes 16 bad keys out of $2^{56}$, a chance of $16 / 2^{56} = 2^{-52}$ for a random key, but implementations should still reject them.

**The complement property.** Write $\bar x$ for the bitwise complement of $x$. For every key and plaintext,

$$
E_k(P) = C \quad\Longrightarrow\quad E_{\bar k}(\bar P) = \bar C .
$$

Complementing the key complements every round key. The expansion only copies bits, so $E(\bar R) = \overline{E(R)}$, and the two complements cancel in the key mixing: $\overline{E(R)} \oplus \bar k = E(R) \oplus k$. The S-boxes see the same input and $F$ gives the same output, so the complemented left half stays complemented after the XOR, and by induction every round keeps both halves complemented. An attacker who knows the ciphertexts of both $P$ and $\bar P$ can test a key $k$ and its complement $\bar k$ with one encryption, which halves the search from $2^{56}$ keys to $2^{55}$.

The program checks four of these facts on the toy implementation: the ignored parity bits, the complement property, the four weak keys and one semi-weak pair.

<details><summary>Full program: four properties of DES</summary>

```python title="desprops.py"
# Four properties of DES, checked on the toy implementation. For learning only.
from des import des, round_keys

M = (1 << 64) - 1
key, pt = int("0123456789ABCDEF", 16), int("4E6F772069732074", 16)
ct = des(pt, key)

# 1. Parity: the low bit of each key byte is ignored, so clearing them changes nothing.
print("parity bits ignored:", des(pt, key & 0xFEFEFEFEFEFEFEFE) == ct)

# 2. Complementation: complement the key and the plaintext, get the complemented ciphertext.
print("complement property:", des(pt ^ M, key ^ M) == ct ^ M)

# 3. Weak keys: all sixteen round keys are equal, so encrypting twice decrypts.
for hexkey in ("0101010101010101", "FEFEFEFEFEFEFEFE", "E0E0E0E0F1F1F1F1", "1F1F1F1F0E0E0E0E"):
    wk = int(hexkey, 16)
    same = len(set(round_keys(wk))) == 1
    print(f"weak key {wk:016X}: one round key {same}, E(E(m)) = m {des(des(pt, wk), wk) == pt}")

# 4. A semi-weak pair: encrypting under one key undoes encryption under the other.
k1, k2 = int("01FE01FE01FE01FE", 16), int("FE01FE01FE01FE01", 16)
print("semi-weak pair:", des(des(pt, k1), k2) == pt)
```

</details>

```text id="desprops-out"
parity bits ignored: True
complement property: True
weak key 0101010101010101: one round key True, E(E(m)) = m True
weak key FEFEFEFEFEFEFEFE: one round key True, E(E(m)) = m True
weak key E0E0E0E0F1F1F1F1: one round key True, E(E(m)) = m True
weak key 1F1F1F1F0E0E0E0E: one round key True, E(E(m)) = m True
semi-weak pair: True
```

<Quiz id="q5" />

## How key search ended DES {#key-search}

DES resisted every published shortcut for nearly two decades. What ended it was trying every key, made feasible by the 56-bit key length the NSA had insisted on.

The danger was pointed out at once. In 1977 Whitfield Diffie and Martin Hellman estimated that a special-purpose machine costing about \$20 million could search all $2^{56}$ keys in about a day. The arithmetic is easy to redo. There are $2^{56} \approx 7.2 \times 10^{16}$ keys, and at $10^{12}$ keys per second a full search takes

$$
\frac{7.2 \times 10^{16}}{10^{12}} = 72{,}000 \text{ s} \approx 20 \text{ hours}.
$$

| Year | Who | Hardware | Time |
|---|---|---|---|
| 1977 | Diffie and Hellman (estimate) | proposed machine, about \$20 million | about a day |
| 1997 | DESCHALL | thousands of volunteer PCs | 96 days |
| 1998 | EFF Deep Crack | custom chips, about \$250,000 | 56 hours |
| 1999 | Deep Crack with distributed.net | custom chips plus volunteer PCs | 22 hours |
| 2006 on | FPGA clusters | \$10,000 to \$50,000 | about 1 to 6 days |

The cost of a key search halves every 18 to 24 months as hardware improves, so a key length that is safe today is a key length with an expiry date. A rough rule for choosing key sizes follows from that. Assume computing power doubles every 2 years and the data must stay secret for 50 years. That is $50 / 2 = 25$ doublings, a factor of $2^{25}$. If about $2^{80}$ operations is the most anyone can afford today, the key needs at least $80 + 25 = 105$ bits. The community settled on 128 bits as the minimum for long-term security.

NIST withdrew DES as a standard in 2005, and it should never be used in a new system. Its replacement, [AES](/aes-rijndael), has a 128-bit block and keys of 128, 192 or 256 bits. Old uses linger: Windows stored passwords as LM hashes, which are built from DES, by default until Windows Vista in 2007, triple DES still protects PINs in some payment networks, and DES survives in older industrial control (SCADA) protocols.

<Quiz id="q6" />

## Double DES and the meet-in-the-middle attack {#double-des}

The obvious way to lengthen the key is to encrypt twice with two independent keys:

$$
C = E_{k_2}\bigl(E_{k_1}(P)\bigr).
$$

There are 112 key bits, so a naive search would try $2^{112}$ pairs. The meet-in-the-middle attack does far better, because it attacks the two halves separately and meets at the intermediate value $X = E_{k_1}(P) = D_{k_2}(C)$.

> [!THEOREM] Meet in the middle
> Double encryption with two independent $\kappa$-bit keys can be broken with about $2 \cdot 2^{\kappa}$ cipher operations and memory for $2^{\kappa}$ table entries, given one known plaintext-ciphertext pair and a second pair to confirm.

1. For every $k_1$, compute $X = E_{k_1}(P)$ and store $(X, k_1)$ in a table indexed by $X$.
2. For every $k_2$, compute $D_{k_2}(C)$ and look it up in the table.
3. Each match gives a candidate pair $(k_1, k_2)$.
4. Test each candidate on a second pair $(P', C')$; the right pair passes and the others fail.

![P on the left enters E under k1 and C on the right enters D under k2; the arrows meet at a circle X in the middle. Below, a two-column table lists middle values X with their keys k1, filled from the left by encrypting P under every first key and searched from the right by decrypting C under every second key. A hit is a candidate pair k1, k2.](figures/mitm.svg)

*Figure 4. Meet in the middle: fill a table going forwards from $P$, search it going backwards from $C$.*

For DES the work is $2^{56}$ encryptions plus $2^{56}$ decryptions, $2^{57}$ operations in all, so double DES gives about 57 bits of security, one bit more than single DES. The memory is the hard part. Each table entry holds a 64-bit middle value and a 56-bit key, 15 bytes, and

$$
2^{56} \times 15 \approx 1.08 \times 10^{18} \text{ bytes},
$$

about an exabyte. Time-memory trade-offs shrink the table at the cost of extra computation, but the conclusion stands. Wrong pairs match too: of the $2^{112}$ key pairs, each wrong one hits the 64-bit middle value by chance with probability $2^{-64}$, so about $2^{48}$ false candidates survive the first pair and the second pair removes them.

The program attacks a toy cipher with 16-bit keys and 32-bit blocks, where searching all key pairs would take $2^{32}$ trials.

```python title="mitm.py"
# Meet-in-the-middle on double encryption with a toy cipher: 32-bit blocks,
# 16-bit keys, four Feistel rounds with a hash as F. For learning only.
import hashlib

def F(r, k, i):                      # 16 bits from a hash of round, key and half
    h = hashlib.sha256(bytes([i]) + k.to_bytes(2, "big") + r.to_bytes(2, "big"))
    return int.from_bytes(h.digest()[:2], "big")

def E(x, k, decrypt=False):
    l, r = x >> 16, x & 0xFFFF
    for i in (3, 2, 1, 0) if decrypt else (0, 1, 2, 3):
        l, r = r, l ^ F(r, k, i)
    return (r << 16) | l             # final swap

K1, K2 = 0x2A17, 0xC0DE              # the secret pair, 32 key bits in all
(p, c), (p2, c2) = [(m, E(E(m, K1), K2)) for m in (1234567890, 987654321)]

table = {}                           # middle value -> every k1 that gives it
for k1 in range(1 << 16):
    table.setdefault(E(p, k1), []).append(k1)
print("table:", 1 << 16, "keys under", len(table), "distinct middle values")
cands = [(k1, k2) for k2 in range(1 << 16) for k1 in table.get(E(c, k2, True), [])]
print("cipher calls:", 2 * (1 << 16), "instead of", 1 << 32)
print("candidates from one pair:", len(cands))
found = [(a, b) for a, b in cands if E(E(p2, a), b) == c2]
print("after the second pair:", [f"{a:04X} {b:04X}" for a, b in found])
```

```text id="mitm-out"
table: 65536 keys under 65536 distinct middle values
cipher calls: 131072 instead of 4294967296
candidates from one pair: 2
after the second pair: ['2A17 C0DE']
```

The table keeps a list of first keys for each middle value, since two keys can give the same one. The first pair leaves two candidates, the true pair and one false match, close to the $2^{32} \times 2^{-32} = 1$ false match the counting argument predicts, and the second pair leaves only the true keys.

<Quiz id="q7" />

## Triple DES {#triple-des}

Triple DES, in its standard EDE (encrypt-decrypt-encrypt) form, is

$$
C = E_{k_3}\bigl(D_{k_2}(E_{k_1}(P))\bigr).
$$

The decryption in the middle gives backward compatibility: with $k_1 = k_2 = k_3$ the first two steps cancel and triple DES becomes single DES, so one piece of hardware could talk to both old and new systems.

**Three independent keys** give 168 key bits. A meet-in-the-middle attack still applies, with one DES step on one side of the middle and two on the other, and costs about $2^{112}$ operations, which is well out of reach. The price is speed: every block costs three DES operations, three times the work of single DES, and triple DES is much slower than AES in software. NIST rates three-key triple DES at 112 bits of security and disallowed it for encryption after 2023.

**Two keys** ($k_3 = k_1$) give 112 key bits, but known-plaintext attacks bring the cost down to about $2^{80}$, the strength NIST assigns it. That is below the 112-bit minimum, and NIST disallowed two-key triple DES for encryption after 2015.

| Scheme | Keys | Key bits | Best attack |
|---|---|---|---|
| Single DES | 1 | 56 | $2^{56}$, brute force |
| Double DES | 2 | 112 | $2^{57}$, meet in the middle |
| Triple DES, two keys | 2 | 112 | about $2^{80}$ |
| Triple DES, three keys | 3 | 168 | $2^{112}$, meet in the middle |

The lesson is that naive cascading does not multiply security. Doubling the key bits of DES bought one bit of strength, and only a third stage pushed the attack cost to $2^{112}$.

<Quiz id="q8" />

## What DES left behind {#legacy}

DES was a public standard that anyone could analyse, and its security rested on the key alone. Twenty years of open analysis that found no practical shortcut made a strong case for Kerckhoffs's principle. Its S-boxes showed that careful design can anticipate attacks the public does not yet know. Its fall showed that a key length has to grow with the computing power of the attacker. And its open, documented evaluation became the model for the public competition that chose its successor.

DES itself died by brute force, with its 16 Feistel rounds intact. The [next chapter](/aes-rijndael) follows that competition and the substitution-permutation network it chose, AES.

## Sources {#sources}

- H. Feistel, "Cryptography and Computer Privacy", Scientific American 228(5), 1973.
- M. Luby and C. Rackoff, "How to Construct Pseudorandom Permutations from Pseudorandom Functions", SIAM Journal on Computing 17(2), 1988.
- NBS, FIPS PUB 46, "Data Encryption Standard", 1977; NIST, FIPS PUB 46-3, 1999; withdrawal notice, Federal Register, 19 May 2005.
- NBS, FIPS PUB 81, "DES Modes of Operation", 1980; NIST SP 800-17, "Modes of Operation Validation System (MOVS)", 1998.
- E. Biham and A. Shamir, "Differential Cryptanalysis of DES-like Cryptosystems", Journal of Cryptology 4(1), 1991, and "Differential Cryptanalysis of the Full 16-round DES", CRYPTO 1992.
- D. Coppersmith, "The Data Encryption Standard (DES) and its strength against attacks", IBM Journal of Research and Development 38(3), 1994.
- W. Diffie and M. Hellman, "Exhaustive Cryptanalysis of the NBS Data Encryption Standard", Computer 10(6), 1977.
- R. Merkle and M. Hellman, "On the Security of Multiple Encryption", Communications of the ACM 24(7), 1981.
- P. van Oorschot and M. Wiener, "A Known-Plaintext Attack on Two-Key Triple Encryption", EUROCRYPT 1990.
- S. Even and Y. Mansour, "A Construction of a Cipher from a Single Pseudorandom Permutation", ASIACRYPT 1991; Journal of Cryptology 10(3), 1997.
- NIST SP 800-38G Rev. 1, "Methods for Format-Preserving Encryption", 2019.
- NIST SP 800-67 Rev. 2, "Recommendation for the Triple Data Encryption Algorithm (TDEA) Block Cipher", 2017.
- NIST SP 800-131A Rev. 2, "Transitioning the Use of Cryptographic Algorithms and Key Lengths", 2019.
- Electronic Frontier Foundation, *Cracking DES*, O'Reilly, 1998.
