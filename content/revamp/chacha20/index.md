---
title: "ChaCha20: A Stream Cipher Built from Add, Rotate and XOR"
slug: "chacha20"
date: "2026-12-24"
updated: "2026-12-24"
description: "How ChaCha20 turns a 256-bit key, a nonce and a counter into keystream with nothing but 32-bit additions, rotations and XORs: the quarter-round, the state, column and diagonal rounds, the feed-forward, random access, XChaCha20, its security margin and why it beats AES on processors without AES instructions."
tags: [cryptography, chacha20, stream-cipher, arx, salsa20, xchacha20, rfc-8439]
series: "cryptography"
series_order: 16
teaches: [chacha20, arx-design, chacha-quarter-round, chacha-state-layout, chacha-double-round, chacha-feed-forward, keystream-random-access, chacha-message-limit, hchacha20, reduced-round-chacha, chacha-vectorisation]
mentions: [salsa20, estream, rc4, aes, cache-timing-attack, davies-meyer, pseudorandom-function, ind-cpa, birthday-bound, xchacha20, poly1305, chacha20-poly1305, tls-1-3, wireguard]
prerequisites: [modular-arithmetic, probability-for-cryptographers, pseudorandomness, perfect-secrecy-and-stream-ciphers, lfsrs-rc4-and-stream-cipher-security]
merged_from: []
---

RC4 was fast and fitted in a few lines, and biases in its keystream eventually broke it for every use. Most software that needs a stream cipher today uses ChaCha20 instead. Daniel J. Bernstein published it in 2008 as a refinement of Salsa20, his cipher from 2005 that entered the eSTREAM portfolio, and the 20 in its name is its number of rounds. ChaCha20 encrypts traffic in TLS 1.3, WireGuard, OpenSSH and QUIC, almost always paired with the Poly1305 authenticator, and the Linux kernel's random-number generator is built on it.

This chapter builds ChaCha20 from one small function, the quarter-round, up to a full keystream, following the IETF specification RFC 8439, and each program reproduces a test vector from that document. The programs are models written for learning; real systems should use a vetted cryptographic library.

**Prerequisites:** stream ciphers and nonces from [perfect secrecy and stream ciphers](/perfect-secrecy-and-stream-ciphers), what went wrong with RC4 and what a secure stream cipher must achieve from [LFSRs, RC4 and stream-cipher security](/lfsrs-rc4-and-stream-cipher-security), pseudorandom functions from [pseudorandomness](/pseudorandomness), and arithmetic modulo $2^{32}$ from [modular arithmetic](/modular-arithmetic#ring).

## Add, rotate, XOR {#arx}

ChaCha20 works on 32-bit words and uses three operations on them:

- **addition modulo $2^{32}$**, written $a \boxplus b$: ordinary binary addition with the carry out of the top bit thrown away;
- **XOR**, written $a \oplus b$: bitwise addition with no carries at all;
- **left rotation by a fixed amount**, written $a \lll n$: the bits move $n$ places towards the top, and the $n$ bits that fall off the top re-enter at the bottom.

A design built from these operations alone is called an **ARX** design, for add, rotate, XOR. There are no lookup tables (S-boxes), no multiplications and no branches.

The three operations do different jobs. XOR is linear over the bits: each output bit is the XOR of two input bits. Rotation only moves bits to new positions. Addition is the one nonlinear part, because the carry into a bit is the majority of the two bits below it and the carry coming into them, and a majority is an AND-like function. Rotation then matters for a second reason: carries travel only upwards, so without rotation the lowest bit of every word would depend only on lowest bits forever. Rotating moves well-mixed high bits down to where the next addition carries their influence upwards again.

A few friendly words in hexadecimal make the difference concrete.

- Adding `0000000f` and `00000001` gives `00000010`: the four low bits all carry.
- XORing the same two words gives `0000000e`, because XOR drops every carry.
- Adding `f0000000` and `20000000` gives `10000000`, since the carry out of the top bit is discarded. That is what working modulo $2^{32}$ means.
- Rotating `80000001` left by one place gives `00000003`: the top bit wraps round to the bottom.

**Why ARX code runs in constant time.** On the processors ChaCha20 targets, a 32-bit addition, an XOR and a rotation by a fixed amount take the same time whatever the operand values. ChaCha20 never uses a secret value to choose a memory address or a branch, so its running time depends only on the length of the message, and timing it tells an attacker nothing about the key. Table-based AES software is the contrast. Its S-box is a table lookup at an index that depends on the key, and whether that table entry is in the cache changes the time of the lookup. Cache-timing attacks measure exactly this to recover AES keys, a leak of the kind the [modular-arithmetic chapter](/modular-arithmetic#timing) introduced for exponentiation. Safe and fast AES in software needs dedicated AES instructions, bitsliced code that computes the S-box with logic gates, or careful masking of the lookups; the hardware-security chapter [AES inside out](/aes-inside-out) covers these. ChaCha20 needs none of them and is fast on any processor with 32-bit arithmetic.

> [!DEEPER] Going deeper: where the nonlinearity of addition lives
>
> Write $s = x \boxplus y$ bit by bit. With carries $c_0 = 0$ and $c_{i+1} = \mathrm{maj}(x_i, y_i, c_i)$, the sum bits are $s_i = x_i \oplus y_i \oplus c_i$. So addition is XOR plus a carry word, and the carry word is the nonlinear part: $\mathrm{maj}(u, v, w) = uv \oplus uw \oplus vw$ has degree 2 over GF(2), and $c_i$ for high $i$ has much larger degree because carries compose. Differential and linear cryptanalysis of ARX ciphers works by tracking the probability that a difference passes through these carries unchanged.

<Quiz id="q1" />

## The quarter-round {#quarter-round}

Every round of ChaCha20 is made of one function on four words. The **quarter-round** $\mathrm{QR}(a, b, c, d)$ updates its words in four lines, with all additions modulo $2^{32}$:

$$
\begin{aligned}
a &\mathrel{+}= b; & d &\mathrel{\oplus}= a; & d &\mathrel{\lll}= 16;\\
c &\mathrel{+}= d; & b &\mathrel{\oplus}= c; & b &\mathrel{\lll}= 12;\\
a &\mathrel{+}= b; & d &\mathrel{\oplus}= a; & d &\mathrel{\lll}= 8;\\
c &\mathrel{+}= d; & b &\mathrel{\oplus}= c; & b &\mathrel{\lll}= 7.
\end{aligned}
$$

Each line has the same shape: add one word into a second, XOR the sum into a third, and rotate the third. Lines 1 and 3 change $a$ and $d$, lines 2 and 4 change $c$ and $b$, so every word changes in exactly two of the four lines. Figure 1 draws the data flow.

![Four vertical wires labelled a, b, c and d run from top to bottom. Four stages are stacked down the page. In stage 1, b is added into a, then a is XORed into d and d is rotated left by 16. In stage 2, d is added into c, then c is XORed into b and b is rotated left by 12. Stage 3 repeats stage 1 with a rotation by 8, and stage 4 repeats stage 2 with a rotation by 7. Each wire is changed in exactly two of the four stages.](figures/quarter-round.svg)

*Figure 1. The quarter-round: four add-XOR-rotate lines, each word updated twice.*

**Tracing one quarter-round.** RFC 8439 tests the quarter-round on the input $a =$ `11111111`, $b =$ `01020304`, $c =$ `9b8d6f43`, $d =$ `01234567`. The first line adds $b$ to $a$. No pair of hex digits sums to more than `f`, so there are no carries and $a$ becomes `12131415`. XORing that into $d$ gives `13305172`, and a rotation by 16 swaps the two halves of the word, so $d$ becomes `51721330`. The second line adds this new $d$ to $c$, and now carries do occur. The program runs all four lines and prints the words after each.

```python title="qr.py"
# The ChaCha quarter-round, traced line by line (a model for learning only).
M = 0xFFFFFFFF                       # keep every word to 32 bits


def rotl(x, n):                      # rotate a 32-bit word left by n
    return ((x << n) | (x >> (32 - n))) & M


def quarter_round(a, b, c, d, show=False):
    w = [a, b, c, d]
    # each line: w[i] += w[j]; w[k] ^= w[i]; w[k] <<<= r
    for i, j, k, r in ((0, 1, 3, 16), (2, 3, 1, 12), (0, 1, 3, 8), (2, 3, 1, 7)):
        w[i] = (w[i] + w[j]) & M
        w[k] = rotl(w[k] ^ w[i], r)
        if show:
            print(f"line with rotation {r:2}:", *(f"{x:08x}" for x in w))
    return tuple(w)


start = [int(w, 16) for w in "11111111 01020304 9b8d6f43 01234567".split()]
print("start:                ", *(f"{x:08x}" for x in start))
out = quarter_round(*start, show=True)
rfc = "ea2a92f4 cb1cf8ce 4581472e 5881c4bb"             # RFC 8439, 2.1.1
print("matches RFC 8439:", " ".join(f"{x:08x}" for x in out) == rfc)
```

```text output-of="qr"
start:                 11111111 01020304 9b8d6f43 01234567
line with rotation 16: 12131415 01020304 9b8d6f43 51721330
line with rotation 12: 12131415 d8177edf ecff8273 51721330
line with rotation  8: ea2a92f4 d8177edf ecff8273 5881c4bb
line with rotation  7: ea2a92f4 cb1cf8ce 4581472e 5881c4bb
matches RFC 8439: True
```

The final words agree with the RFC. After the second line $b$ is already `d8177edf`, with no visible relation to `01020304`.

**The rotation amounts.** Bernstein chose 16, 12, 8 and 7 so that, together with the carries, a change in one input bit reaches many output bits within a few quarter-rounds. Salsa20 rotates by 7, 9, 13 and 18 and is arranged differently: each of its lines adds two words, rotates the sum and XORs it into a third word, so each word is updated once per quarter-round. ChaCha's version updates every word twice and spreads a change faster per round, and the attacks published since show it: they reach 8 rounds of Salsa20 but only 7 rounds of ChaCha. The rotations by 16 and 8 bits have a practical bonus as well. They move whole bytes, so vector processors can perform them with a single byte-shuffle instruction.

## The state: constants, key, counter, nonce {#state}

The quarter-round needs words to work on. ChaCha20 keeps 16 of them in a $4 \times 4$ matrix, numbered $x_0$ to $x_{15}$ row by row (Figure 2):

- row 0, $x_0$ to $x_3$, holds four constants;
- rows 1 and 2, $x_4$ to $x_{11}$, hold the 256-bit key as eight words;
- row 3 holds the block counter in $x_{12}$ (32 bits) and the 96-bit nonce in $x_{13}$, $x_{14}$ and $x_{15}$.

That is $4 + 8 + 1 + 3 = 16$ words, or $16 \times 32 = 512$ bits, which is 64 bytes. Bytes become words in little-endian order, so the first byte of the key is the lowest byte of $x_4$.

![A four by four grid of cells labelled x0 to x15 row by row. The top row, x0 to x3, is shaded as the constants and shows the four ASCII pieces "expa", "nd 3", "2-by" and "te k". The middle two rows, x4 to x11, are shaded as the eight key words. In the bottom row, x12 is shaded as the counter and x13, x14 and x15 as the three nonce words. A heading says 16 words of 32 bits make 512 bits, and a legend gives the sizes: constants 128 bits, key 256 bits, counter 32 bits, nonce 96 bits.](figures/state.svg)

*Figure 2. The ChaCha20 state: 16 words of 32 bits, 512 bits in all.*

**The constants.** The four constant words are `61707865`, `3320646e`, `79622d32` and `6b206574`. Read each as four bytes with the lowest byte first and they spell the ASCII text `expand 32-byte k`; the first word, for example, is the bytes `65 78 70 61`, the letters e, x, p and a. Constants that are plain English leave the designer no room to have picked special values with a hidden weakness, and such constants are called **nothing-up-my-sleeve numbers**. They also have a second job. With an all-zero key, an all-zero nonce and counter 0, the state is still not all zeros. That matters because an all-zero state would stay all zeros through every round, as additions, XORs and rotations of zero words all give zero.

The model module used by every program in this chapter does not copy the four words: it computes them by unpacking the 16 bytes of that text as little-endian words.

<Quiz id="q2" />

## Column rounds and diagonal rounds {#rounds}

A round applies four quarter-rounds to four disjoint groups of words, so all 16 words change. ChaCha20 alternates two kinds of round (Figure 3).

- A **column round** works down the columns: $\mathrm{QR}(x_0,x_4,x_8,x_{12})$, $\mathrm{QR}(x_1,x_5,x_9,x_{13})$, $\mathrm{QR}(x_2,x_6,x_{10},x_{14})$ and $\mathrm{QR}(x_3,x_7,x_{11},x_{15})$.
- A **diagonal round** works along the diagonals, which wrap around the right edge: $\mathrm{QR}(x_0,x_5,x_{10},x_{15})$, $\mathrm{QR}(x_1,x_6,x_{11},x_{12})$, $\mathrm{QR}(x_2,x_7,x_8,x_{13})$ and $\mathrm{QR}(x_3,x_4,x_9,x_{14})$.

A column round followed by a diagonal round is a **double round**. ChaCha20 runs 10 double rounds, which is 20 rounds and 80 quarter-rounds per block.

![Two four by four grids side by side. In the left grid, labelled column round, the four columns are filled in four different colours, one colour per quarter-round, for example x0, x4, x8 and x12 in the first colour. In the right grid, labelled diagonal round, each cell carries the colour of its diagonal: x0, x5, x10 and x15 share the first colour; x1, x6, x11 and x12 the second; x2, x7, x8 and x13 the third; x3, x4, x9 and x14 the fourth. Each diagonal takes exactly one cell from every column.](figures/rounds.svg)

*Figure 3. A column round mixes each column; the diagonal round that follows takes one word from every column.*

**Why the two kinds alternate.** After a column round, each word depends on the four words of its own column and on nothing else, because a quarter-round makes each of its outputs depend on all four of its inputs. Each diagonal holds one word from every column, so after the diagonal round each word depends on all 16 input words, the key words included. One double round therefore connects every output word to every input word.

Dependence is the minimum; mixing is a matter of degree. The program in the box below also starts from two states that differ in one bit, counter 0 against counter 1, and counts how many of the 512 state bits differ after a given number of rounds:

| Rounds | 1 | 2 | 3 | 4 | 20 |
|---|---|---|---|---|---|
| Bits that differ | 14 | 192 | 264 | 286 | 267 |

Two unrelated random 512-bit strings differ in 256 bits on average, with a standard deviation of about 11, so from round 3 on the two states look unrelated to a casual test. Careful statistical tests still see structure for a few more rounds, and that is where the attacks in [the security section](#security) start. The cipher runs many more rounds than the three or four that make these counts look random.

<details><summary>Full program: dependencies and changed bits per round</summary>

```python title="diffusion.py"
# How fast ChaCha20 mixes: which input words each word depends on, and how many
# of the 512 state bits change when one input bit is flipped (learning model only).
from chacha import COLUMNS, DIAGONALS, initial_state, qr


def run_rounds(x, rounds):           # round 1 is a column round, round 2 diagonal, ...
    x = list(x)
    for r in range(rounds):
        for q in (COLUMNS if r % 2 == 0 else DIAGONALS):
            qr(x, *q)
    return x


def depends(rounds):                 # set of input words that reach each word
    deps = [{i} for i in range(16)]
    for r in range(rounds):
        for q in (COLUMNS if r % 2 == 0 else DIAGONALS):
            mixed = set().union(*(deps[i] for i in q))
            for i in q:
                deps[i] = mixed
    return deps


for r in (1, 2):
    print(f"after {r} round(s): word 0 depends on {len(depends(r)[0])} words,",
          f"every word on all 16: {all(len(d) == 16 for d in depends(r))}")

key, nonce = bytes(range(32)), bytes(12)
s0 = initial_state(key, 0, nonce)
s1 = initial_state(key, 1, nonce)    # the same state with the counter's lowest bit flipped
for r in (1, 2, 3, 4, 20):
    a, b = run_rounds(s0, r), run_rounds(s1, r)
    flips = sum(bin(u ^ v).count("1") for u, v in zip(a, b))
    print(f"rounds {r:2}: {flips:3} of 512 bits differ")
```

```text output-of="diffusion"
after 1 round(s): word 0 depends on 4 words, every word on all 16: False
after 2 round(s): word 0 depends on 16 words, every word on all 16: True
rounds  1:  14 of 512 bits differ
rounds  2: 192 of 512 bits differ
rounds  3: 264 of 512 bits differ
rounds  4: 286 of 512 bits differ
rounds 20: 267 of 512 bits differ
```

</details>

**The block function.** Put together, ChaCha20 turns a key, a counter and a nonce into 64 bytes of keystream. Here is the heart of the model module that the later programs import; the quarter-round `qr` is the one traced above, written on positions of the state.

```python id="block-core"
def initial_state(key, counter, nonce):          # 32-byte key, 12-byte nonce
    return [*CONST, *struct.unpack("<8I", key), counter, *struct.unpack("<3I", nonce)]


def permute(x, double_rounds=10):                # 20 rounds, no feed-forward
    x = list(x)
    for _ in range(double_rounds):
        for q in COLUMNS + DIAGONALS:
            qr(x, *q)
    return x


def block(key, counter, nonce):                  # 64 bytes of keystream
    s = initial_state(key, counter, nonce)
    out = [(w + v) & M for w, v in zip(permute(s), s)]   # the feed-forward
    return struct.pack("<16I", *out)
```

Run as a program, the module computes the block in RFC 8439's block-function test (the key bytes 0 to 31, counter 1, a nonce ending in `4a 00 00 00 00`) and compares all 64 bytes:

```text output-of="chacha"
constants: 61707865 3320646e 79622d32 6b206574
first 16 keystream bytes: 10f1e7e4d13b5915500fdd1fa32071c4
matches RFC 8439: True
```

<details><summary>Full program: the ChaCha20 block function with its RFC 8439 test</summary>

```python title="chacha.py"
# The ChaCha20 block function from RFC 8439, written for learning only.
import struct

M = 0xFFFFFFFF
CONST = struct.unpack("<4I", b"expand 32-byte k")    # row 0 of the state
COLUMNS = [(0, 4, 8, 12), (1, 5, 9, 13), (2, 6, 10, 14), (3, 7, 11, 15)]
DIAGONALS = [(0, 5, 10, 15), (1, 6, 11, 12), (2, 7, 8, 13), (3, 4, 9, 14)]


def rotl(x, n):
    return ((x << n) | (x >> (32 - n))) & M


def qr(x, a, b, c, d):               # quarter-round on four words of the state x
    x[a] = (x[a] + x[b]) & M; x[d] = rotl(x[d] ^ x[a], 16)
    x[c] = (x[c] + x[d]) & M; x[b] = rotl(x[b] ^ x[c], 12)
    x[a] = (x[a] + x[b]) & M; x[d] = rotl(x[d] ^ x[a], 8)
    x[c] = (x[c] + x[d]) & M; x[b] = rotl(x[b] ^ x[c], 7)


def initial_state(key, counter, nonce):          # 32-byte key, 12-byte nonce
    return [*CONST, *struct.unpack("<8I", key), counter, *struct.unpack("<3I", nonce)]


def permute(x, double_rounds=10):                # 20 rounds, no feed-forward
    x = list(x)
    for _ in range(double_rounds):
        for q in COLUMNS + DIAGONALS:
            qr(x, *q)
    return x


def block(key, counter, nonce):                  # 64 bytes of keystream
    s = initial_state(key, counter, nonce)
    out = [(w + v) & M for w, v in zip(permute(s), s)]   # the feed-forward
    return struct.pack("<16I", *out)


if __name__ == "__main__":
    key = bytes(range(32))
    nonce = bytes.fromhex("000000090000004a00000000")
    ks = block(key, 1, nonce)
    rfc = bytes.fromhex(                         # RFC 8439, 2.3.2
        "10f1e7e4d13b5915500fdd1fa32071c4c7d1f4c733c068030422aa9ac3d46c4e"
        "d2826446079faa0914c2d705d98b02a2b5129cd1de164eb9cbd083e8a2503c4e")
    print("constants:", " ".join(f"{w:08x}" for w in CONST))
    print("first 16 keystream bytes:", ks[:16].hex())
    print("matches RFC 8439:", ks == rfc)
```

</details>

<Quiz id="q3" />

## The feed-forward {#feed-forward}

The last line of `block` adds the input state back onto the output of the 20 rounds, word by word modulo $2^{32}$. This step, the **feed-forward**, is what stops anyone from running the block function backwards.

Every step of a quarter-round can be undone: subtraction undoes addition, XOR undoes itself, and rotating right by $n$ undoes rotating left by $n$. So the 20 rounds form a permutation $\pi$ of the $2^{512}$ possible states, and anyone can compute $\pi^{-1}$, which contains no key. Suppose ChaCha20 published $\pi(x)$ as its keystream. An attacker who knows one block of plaintext also knows that block of keystream, applies $\pi^{-1}$, and reads the key in words 4 to 11 of the result. The program does exactly that, then tries the same attack on the real output $\pi(x) \boxplus x$.

```python title="invert.py"
# Why ChaCha20 adds the input back: the 20 rounds alone run backwards.
import struct
from chacha import COLUMNS, DIAGONALS, M, block, initial_state, permute


def rotr(x, n):
    return ((x >> n) | (x << (32 - n))) & M


def qr_inverse(x, a, b, c, d):        # undo the four lines, last one first
    x[b] = rotr(x[b], 7) ^ x[c];  x[c] = (x[c] - x[d]) & M
    x[d] = rotr(x[d], 8) ^ x[a];  x[a] = (x[a] - x[b]) & M
    x[b] = rotr(x[b], 12) ^ x[c]; x[c] = (x[c] - x[d]) & M
    x[d] = rotr(x[d], 16) ^ x[a]; x[a] = (x[a] - x[b]) & M


secret = bytes.fromhex("c0ffee" * 10 + "ab12")    # a 32-byte key
nonce = bytes(12)
leaked = permute(initial_state(secret, 7, nonce))  # output without feed-forward
x = list(leaked)
for _ in range(10):
    for q in reversed(COLUMNS + DIAGONALS):
        qr_inverse(x, *q)
print("key words recovered:", struct.pack("<8I", *x[4:12]) == secret)
real = struct.unpack("<16I", block(secret, 7, nonce))   # with feed-forward
y = list(real)
for _ in range(10):
    for q in reversed(COLUMNS + DIAGONALS):
        qr_inverse(y, *q)
print("same attack on the real output:", struct.pack("<8I", *y[4:12]) == secret)
print("constants after the attack:", " ".join(f"{w:08x}" for w in y[:4]))
```

```text output-of="invert"
key words recovered: True
same attack on the real output: False
constants after the attack: 2c624ffd 1d2701e3 199c8748 1d56e4d7
```

With the feed-forward, the attacker holds $y = \pi(x) \boxplus x$, where eight of the sixteen words of $x$ are the unknown key. Recovering $x$ means solving an equation with $x$ on both sides of a permutation, and no method much better than guessing the key is known. The map $x \mapsto \pi(x) \boxplus x$ is believed to be one-way in this sense, although nobody has proved it. Running the inverse rounds on the real output gives unrelated words, and even the four constants, which the attacker knows, fail to come back.

Hash functions use the same trick. The **Davies-Meyer** construction turns a block cipher $E$ into a compression function by computing $h_i = E_{m_i}(h_{i-1}) \oplus h_{i-1}$: the chaining value is fed forward around the cipher, so knowing the output does not let anyone step back to the input. SHA-256 is built this way, with additions modulo $2^{32}$ in place of the XOR, as the hardware-security chapter on [hashes and MACs](/hashes-macs-and-lightweight-aead#sha256) shows. ChaCha20 applies the idea to a fixed, keyless permutation, with the key as part of the input.

<Quiz id="q4" />

## Keystream, counters and random access {#keystream}

To encrypt, ChaCha20 computes keystream blocks for consecutive counter values and XORs them with the message, like every stream cipher in [the earlier chapter](/perfect-secrecy-and-stream-ciphers). For key $k$, nonce $n$ and starting counter $j_0$,

$$
\begin{aligned}
z_i &= \mathrm{ChaCha20Block}(k,\ j_0 + i,\ n),\\
c &= m \oplus (z_0 \,\|\, z_1 \,\|\, z_2 \,\|\, \cdots).
\end{aligned}
$$

The message is cut into 64-byte pieces, piece $i$ is XORed with block $z_i$, and the last piece, which may be shorter, uses only as many keystream bytes as it needs. Decryption is the same operation. RFC 8439 starts its encryption example at counter 1, because ChaCha20-Poly1305 reserves counter 0 for deriving its authentication key.

```python id="stream-core"
def encrypt(key, nonce, msg, counter=1):
    out = bytearray()
    for i in range(0, len(msg), 64):              # one 64-byte block per counter
        ks = block(key, counter + i // 64, nonce)
        out += bytes(m ^ k for m, k in zip(msg[i:i + 64], ks))  # zip trims the last block
    return bytes(out)


def byte_at(key, nonce, ct, i, counter=1):        # decrypt byte i without the others
    return ct[i] ^ block(key, counter + i // 64, nonce)[i % 64]
```

The full program encrypts the RFC's 114-byte test sentence, which begins "Ladies and Gentlemen of the class of '99", and compares every ciphertext byte with the RFC.

```text output-of="stream"
114 bytes, blocks used: 2
ciphertext starts: 6e2e359a2568f980
matches RFC 8439: True
decrypts back: True
byte 100 alone: 'n', from counter 2
```

<details><summary>Full program: encryption with the RFC 8439 test vector</summary>

```python title="stream.py"
# ChaCha20 encryption: XOR with keystream blocks 1, 2, 3, ... (learning model only).
from chacha import block


def encrypt(key, nonce, msg, counter=1):
    out = bytearray()
    for i in range(0, len(msg), 64):              # one 64-byte block per counter
        ks = block(key, counter + i // 64, nonce)
        out += bytes(m ^ k for m, k in zip(msg[i:i + 64], ks))  # zip trims the last block
    return bytes(out)


def byte_at(key, nonce, ct, i, counter=1):        # decrypt byte i without the others
    return ct[i] ^ block(key, counter + i // 64, nonce)[i % 64]


key, nonce = bytes(range(32)), bytes.fromhex("000000000000004a00000000")
msg = (b"Ladies and Gentlemen of the class of '99: If I could offer you "
       b"only one tip for the future, sunscreen would be it.")
rfc = bytes.fromhex(                              # RFC 8439, 2.4.2
    "6e2e359a2568f98041ba0728dd0d6981e97e7aec1d4360c20a27afccfd9fae0b"
    "f91b65c5524733ab8f593dabcd62b3571639d624e65152ab8f530c359f0861d8"
    "07ca0dbf500d6a6156a38e088a22b65e52bc514d16ccf806818ce91ab7793736"
    "5af90bbf74a35be6b40b8eedf2785e42874d")
ct = encrypt(key, nonce, msg)
print(len(msg), "bytes, blocks used:", -(-len(msg) // 64))
print("ciphertext starts:", ct[:8].hex())
print("matches RFC 8439:", ct == rfc)
print("decrypts back:", encrypt(key, nonce, ct) == msg)
i = 100
print(f"byte {i} alone: {chr(byte_at(key, nonce, ct, i))!r}, from counter {1 + i // 64}")
```

</details>

The 114-byte sentence takes two blocks: 64 bytes from counter 1 and the remaining 50 from counter 2, whose last 14 keystream bytes are never used (Figure 4).

![A row of four keystream blocks labelled counter 1, counter 2, counter 3 and counter 4, each 64 bytes wide, under the same key and nonce. Above them the message bytes are marked 0 to 63, 64 to 127, 128 to 191 and 192 to 255. Byte 100 of the message is highlighted; an arrow shows that it needs only the block with counter 2, at offset 36 inside that block. A note says that each block is computed on its own.](figures/keystream.svg)

*Figure 4. Byte $i$ of a message uses byte $i \bmod 64$ of the block with counter $j_0 + \lfloor i/64 \rfloor$, here with $j_0 = 1$.*

**Random access and parallelism.** Byte $i$ of the message uses byte $i \bmod 64$ of block $z_{\lfloor i/64 \rfloor}$, so a reader can decrypt any part of a message without touching the rest. The program decrypts byte 100 alone: $\lfloor 100/64 \rfloor = 1$, so it computes the single block with counter $1 + 1 = 2$ and uses its byte $100 \bmod 64 = 36$, which recovers the letter n of "sunscreen". Disk and database encryption use this to read one sector or one record, and a network receiver can decrypt packets that arrive out of order or after a loss. RC4 has no such shortcut. Its state changes with every output byte, so reaching byte 1,000,000 means generating all the bytes before it. ChaCha20's blocks are independent of each other, so they can also be computed in parallel, which is what makes the cipher fast on vector hardware (see [speed and deployment](#performance)).

**How much one nonce can encrypt.** The counter has 32 bits, so one key and nonce give at most $2^{32}$ blocks of 64 bytes:

$$
2^{32} \times 64 = 2^{32} \times 2^{6} = 2^{38} \text{ bytes},
$$

which is 256 GiB, about 275 billion bytes. An implementation must stop there, because a counter that wrapped round to 0 would repeat keystream. In ChaCha20-Poly1305, which spends block 0 on the authentication key, the limit is one block less: 274,877,906,880 bytes.

> [!DEEPER] Going deeper: the original 64-bit split
>
> Bernstein's original ChaCha divides row 3 differently: a 64-bit block counter in $x_{12}, x_{13}$ and a 64-bit nonce in $x_{14}, x_{15}$. That allows $2^{64}$ blocks, or $2^{70}$ bytes, per nonce, but only $2^{64}$ nonces. RFC 8439 moved one word from the counter to the nonce because IETF protocols build 96-bit nonces from a fixed part and a record number, and no single record or packet comes close to 256 GiB. Libraries implement both layouts, so the two ends of a connection have to agree on which one they use.

<Quiz id="q5" />

## Nonces and XChaCha20 {#xchacha20}

A nonce must never repeat under the same key. Two messages encrypted with the same key, nonce and counters share their keystream, and the XOR of the two ciphertexts is the XOR of the two plaintexts, the two-time pad of [the earlier chapter](/perfect-secrecy-and-stream-ciphers). TLS 1.3 avoids repeats by building each record's nonce from a record counter. An application that instead picks nonces at random faces a birthday problem: with $q$ random 96-bit nonces, the probability that some two are equal is at most

$$
\frac{q(q-1)}{2 \cdot 2^{96}} < \frac{q^2}{2^{97}}
$$

by [the birthday bound](/probability-for-cryptographers#birthday). For $q = 2^{32}$ messages the exact probability is about $1.2 \times 10^{-10}$, which is harmless. At $q = 2^{48}$ it is about 0.39, and the bound gives $2^{96}/2^{97} = 1/2$. A busy service encrypting many messages under one key with random nonces would meet a repeat long before the key itself were in any danger.

**XChaCha20** solves this by extending the nonce to 192 bits (24 bytes) in two steps.

1. **Derive a subkey.** HChaCha20 takes the key and the first 16 nonce bytes, places the 16 bytes in row 3 instead of a counter and nonce, runs the 20 rounds, skips the feed-forward and keeps only rows 0 and 3 of the result: words $x_0$ to $x_3$ and $x_{12}$ to $x_{15}$, 256 bits in all.
2. **Encrypt.** Run ordinary ChaCha20 with that subkey and the 96-bit nonce made of four zero bytes followed by the last 8 nonce bytes.

With 192 random bits per nonce, a repeat becomes likely only near $2^{96}$ messages, so random nonces are safe in practice. A program in the box below reproduces the HChaCha20 test vector of the IETF XChaCha draft and prints the collision probabilities for both nonce sizes. An IETF draft describes XChaCha20, and libsodium, among other libraries, implements it.

<details><summary>Full program: HChaCha20 and nonce-collision odds</summary>

```python title="xchacha.py"
# HChaCha20 and XChaCha20 from the IETF XChaCha draft, plus nonce-collision odds.
import math
import struct
from chacha import CONST, block, permute


def hchacha20(key, nonce16):          # 20 rounds, no feed-forward; keep rows 0 and 3
    x = permute([*CONST, *struct.unpack("<8I", key), *struct.unpack("<4I", nonce16)])
    return struct.pack("<8I", *x[0:4], *x[12:16])


def xchacha20_block(key, counter, nonce24):
    subkey = hchacha20(key, nonce24[:16])
    return block(subkey, counter, bytes(4) + nonce24[16:])


key = bytes(range(32))
sub = hchacha20(key, bytes.fromhex("000000090000004a0000000031415927"))
print("HChaCha20 subkey matches the draft (2.2.1):", sub.hex() ==
      "82413b4227b27bfed30e42508a877d73a0f9e4d58a74a853c12ec41326d3ecdc")


def p_collide(q, bits):               # chance that q random nonces repeat
    return -math.expm1(-q * (q - 1) / 2 ** (bits + 1))


for e in (32, 40, 48):
    print(f"2^{e} random nonces: 96-bit {p_collide(2**e, 96):.1e},"
          f" 192-bit {p_collide(2**e, 192):.1e}")
```

```text output-of="xchacha"
HChaCha20 subkey matches the draft (2.2.1): True
2^32 random nonces: 96-bit 1.2e-10, 192-bit 1.5e-39
2^40 random nonces: 96-bit 7.6e-06, 192-bit 9.6e-35
2^48 random nonces: 96-bit 3.9e-01, 192-bit 6.3e-30
```

</details>

> [!DEEPER] Going deeper: why HChaCha20 may skip the feed-forward
>
> The feed-forward stops an attacker from running the rounds backwards from a known output. HChaCha20's output is secret: it is a key that is never revealed. Even if it leaked, the attacker would hold only rows 0 and 3 of the final state, half the words, and inverting the rounds needs all 16. The words that are kept are also exactly the positions of the known constants and nonce, so adding the input back would only add public values to them. Bernstein proved, for the same construction on Salsa20 (XSalsa20), that the extended cipher is as secure as the original as long as the core behaves as a pseudorandom function, and the argument carries over to XChaCha20.

<Quiz id="q6" />

## How secure ChaCha20 is {#security}

The security argument has two parts. The first is a reduction. Treat the block function, with the key as its secret input and the counter and nonce as its public input, as a pseudorandom function from [pseudorandomness](/pseudorandomness). If it is one, then for an efficient adversary who never repeats a nonce the keystream blocks are indistinguishable from independent random strings, and the proof from [stream-cipher security](/lfsrs-rc4-and-stream-cipher-security) shows that ChaCha20 is IND-CPA secure. The second part is evidence that the assumption holds: years of public cryptanalysis trying to tell reduced-round versions from random.

| Rounds | Best known attack, approximate effort | Status |
|---|---|---|
| 6 | $2^{57}$ | broken |
| 7 | $2^{148}$ | broken in theory |
| 8 | none faster than $2^{256}$ | secure |
| 20 | none faster than $2^{256}$ | secure, with a large margin |

A brute-force search over the 256-bit key costs about $2^{256}$ block computations, and no attack on the full 20 rounds does better. The attacks on 6 and 7 rounds exploit the slow start seen in [the rounds section](#rounds): a difference in one or two input bits leaves a detectable bias in a few output bits after three or four rounds, and the attacker guesses part of the key to peel off the remaining rounds and test for that bias. Seven attacked rounds against twenty used is a wide margin. Some researchers argue that fewer rounds would be enough, and 8-round and 12-round variants exist (Adiantum, mentioned below, uses 12), but the standard is 20.

**What ChaCha20 does not provide.** ChaCha20 hides the message and does nothing else. An attacker who flips bit $i$ of the ciphertext changes bit $i$ of what the receiver decrypts, and nothing warns the receiver. This is why ChaCha20 is almost always used with the Poly1305 authenticator as ChaCha20-Poly1305, an authenticated encryption scheme that a later chapter builds.

> [!DEEPER] Going deeper: the bound in numbers
>
> For an adversary $A$ who sees $q$ messages under random 96-bit nonces, the IND-CPA advantage of ChaCha20 satisfies
>
> $$
> \mathrm{Adv}^{\mathrm{cpa}}(A) \le \mathrm{Adv}^{\mathrm{prf}}(B) + \frac{q^2}{2^{97}},
> $$
>
> where $B$ is a PRF adversary about as fast as $A$ that makes one query per keystream block. The second term is the nonce-collision probability from [the nonce section](#xchacha20); it is zero when nonces come from a counter. Nothing in the cipher's design bounds the first term: the claim that it is tiny for every fast $B$ is the assumption that cryptanalysis tests.

## Speed, vectors and deployment {#performance}

ChaCha20's speed relative to AES depends on what the processor offers. On a modern x86-64 processor, approximate figures in cycles per byte are:

| Cipher | Without AES instructions | With AES-NI |
|---|---|---|
| ChaCha20 | 3.5 | 1.5 |
| AES-128 in counter mode | 7.5 | 0.7 |

Without AES instructions ChaCha20 is about $7.5 / 3.5 \approx 2.1$ times as fast as AES-128-CTR, and it stays constant-time while table-based AES does not. At 3 GHz, 3.5 cycles per byte is about 860 million bytes per second. ChaCha20 itself never uses AES instructions; its lower figure in the second column comes from the wide vector units that processors with AES-NI also have. With AES-NI the order reverses and AES-CTR is about $1.5 / 0.7 \approx 2.1$ times as fast, so AES-GCM usually wins on desktop and server processors. This is why many TLS clients on phones without AES hardware put ChaCha20-Poly1305 first in their list of preferred ciphers and desktops put AES-GCM first.

**Vector units.** ChaCha20 vectorises in two ways. Inside one block, a column round applies the same quarter-round to four columns, so with each row of the state in one 128-bit register of four 32-bit lanes (SSE2 on x86, NEON on Arm), one vector quarter-round performs all four column quarter-rounds. A diagonal round becomes a column round after rotating rows 1, 2 and 3 by one, two and three lanes, and the rows are rotated back afterwards. Across blocks, the independent counters let a register hold the same word of several blocks: 4 blocks in 128 bits, 8 in a 256-bit AVX2 register and 16 in a 512-bit AVX-512 register. AVX2 implementations exceed 2 GB per second on one core. The program in the box below uses NumPy arrays as stand-ins for vector registers, applies both ideas to 1024 blocks at once, and checks the result against the scalar block function.

<details><summary>Full program: ChaCha20 with rows as vectors</summary>

```python title="simd.py"
# ChaCha20 the way SIMD code computes it: each row of the state is a vector, and
# many blocks run side by side (NumPy stands in for vector registers; learning only).
import numpy as np
from chacha import block, initial_state


def rotl(v, n):
    return (v << np.uint32(n)) | (v >> np.uint32(32 - n))


def qr_rows(a, b, c, d):             # four quarter-rounds at once, one per lane
    a += b; d ^= a; d[:] = rotl(d, 16)
    c += d; b ^= c; b[:] = rotl(b, 12)
    a += b; d ^= a; d[:] = rotl(d, 8)
    c += d; b ^= c; b[:] = rotl(b, 7)


def blocks(key, nonce, first, count):    # `count` keystream blocks in one pass
    s = np.array([initial_state(key, first + j, nonce) for j in range(count)],
                 dtype=np.uint32).reshape(count, 4, 4)
    x = s.copy()
    a, b, c, d = (x[:, i, :] for i in range(4))   # views: rows of every block
    for _ in range(10):
        qr_rows(a, b, c, d)                          # column round
        b[:], c[:], d[:] = np.roll(b, -1, 1), np.roll(c, -2, 1), np.roll(d, -3, 1)
        qr_rows(a, b, c, d)                          # diagonal round on shifted rows
        b[:], c[:], d[:] = np.roll(b, 1, 1), np.roll(c, 2, 1), np.roll(d, 3, 1)
    return (x + s).astype("<u4").tobytes()           # feed-forward, then little-endian


key, nonce = bytes(range(32)), bytes.fromhex("000000090000004a00000000")
n = 1024
fast = blocks(key, nonce, 1, n)
slow = b"".join(block(key, 1 + j, nonce) for j in range(n))
print(f"{n} blocks = {len(fast)} bytes, vector form equals scalar form:", fast == slow)
print("first 16 bytes:", fast[:16].hex())
```

```text output-of="simd"
1024 blocks = 65536 bytes, vector form equals scalar form: True
first 16 bytes: 10f1e7e4d13b5915500fdd1fa32071c4
```

</details>

**Why use it instead of AES.** Three reasons recur. ChaCha20 needs no special hardware to be fast. Its timing is independent of the data on every processor, whereas AES in software is exposed to cache-timing attacks unless it is bitsliced or uses AES instructions. And it gives the world a second standard cipher of a completely different design, ready to take over if AES were ever weakened.

**Where it runs.**

- TLS 1.3 (RFC 8446) lists `TLS_CHACHA20_POLY1305_SHA256` among the cipher suites implementations should support, next to the AES-GCM suites.
- WireGuard uses ChaCha20-Poly1305 and no other cipher.
- QUIC and HTTP/3 connections from phones commonly choose it, as Google's QUIC did on mobile.
- OpenSSH has offered `chacha20-poly1305@openssh.com` since version 6.5.
- Linux disk encryption (dm-crypt) and Android's file-based encryption can use Adiantum, built on 12-round XChaCha, on devices without AES hardware.
- The Linux kernel's random-number generator, behind `/dev/urandom`, has used ChaCha20 since version 4.8.

<Quiz id="q7" />

## Exercise: one archive, how many nonces {#exercise}

A backup tool encrypts a single archive of $600 \times 10^9$ bytes with ChaCha20 under one key. (a) What is the smallest number of distinct nonces it needs? (b) A second design encrypts every 4096-byte chunk of the archive separately, each under its own random 96-bit nonce. How many chunks are there, and how likely is a nonce repeat?

> [!SOLUTION] Show solution
>
> 1. One nonce covers at most $2^{38} = 274{,}877{,}906{,}944$ bytes.
> 2. For (a), divide and round up:
>
>    $$
>    \left\lceil \frac{600 \times 10^9}{2^{38}} \right\rceil = \lceil 2.18 \rceil = 3 \text{ nonces}.
>    $$
>
> 3. For (b), the number of chunks is
>
>    $$
>    \begin{aligned}
>    q &= \frac{600 \times 10^9}{4096} \approx 146.5 \text{ million}\\
>      &\approx 2^{27.1}.
>    \end{aligned}
>    $$
>
> 4. The birthday bound gives
>
>    $$
>    \Pr[\text{repeat}] < \frac{q^2}{2^{97}} \approx 1.4 \times 10^{-13},
>    $$
>
>    so random nonces are safe at this scale. The danger zone starts around $2^{48}$ chunks, which at 4096 bytes each is about $1.2 \times 10^{18}$ bytes under a single key.
