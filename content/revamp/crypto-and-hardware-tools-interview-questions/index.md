---
title: "Cryptography for Hardware and Hardware Tools in Interview Questions"
slug: "crypto-and-hardware-tools-interview-questions"
date: "2026-12-23"
updated: "2026-12-23"
description: "Thirty-one interview questions on cryptography as hardware sees it and on the tools of hardware security: security strength, AES internals and T-tables, RSA, CRT and the Montgomery ladder, modes and nonce reuse, MACs, crypto instructions, RTL simulation, synthesis area and overhead reporting, each with a worked answer that links to the chapter teaching it."
tags: [hardware-security, interview-questions, aes, rsa, ecc, cipher-modes, mac, crypto-extensions, systemverilog, verilator, yosys, benchmarking]
series: "hardware-security"
series_order: 27
teaches: [hws-question-bank-crypto-and-hardware-tools]
mentions: [hws-security-strength-bits, hws-aes-round-structure, hws-square-and-multiply, hws-ctr-mode, hws-merkle-damgard-and-sha2, hws-riscv-scalar-crypto]
prerequisites: [measuring-performance-overhead]
merged_from: []
---

Interviews for secure-hardware, cryptographic-engineering and design-verification roles probe two kinds of knowledge. The first is cryptography as an implementer meets it: what a key is worth, what a mode promises, where a table lookup or a conditional subtraction turns into a leak. The second is the toolchain: reading RTL, simulating it, injecting faults into it, measuring what it costs in area and in time, and reporting that cost honestly. This chapter collects thirty-one questions on Parts III and IV of the course. Each question comes first and its full answer sits in a box underneath, so you can work on paper before you compare. Every answer links to the chapter that teaches the idea in depth. Three short Python programs and two small hardware descriptions compute the numbers that take more than a line of arithmetic. The questions grow harder within each group, and the last one is a whiteboard design that uses all of them.

**Prerequisites:** Parts III and IV of this series, ending with [measuring the cost of a defence](/measuring-performance-overhead).

## Keys, nonces and what encryption promises {#essentials}

The first three questions test whether you can put a number on a key and say what a cipher does and does not guarantee. Interviewers ask them early because a wrong answer here makes every later design suspect.

### Question 1. What is this key really worth? {#strength-chain}

A secure microcontroller encrypts its external flash with AES-256. Each device's key is generated on chip at manufacturing and sent to the vendor's server wrapped under the server's RSA-2048 public key. (a) What security strength does the design provide, in bits? (b) A review finds that the on-chip generator delivered only 40 bits of entropy per key. What is the strength now, and how long does an exhaustive search take at $10^{9}$ keys per second? (c) How long would a search at the strength found in (a) take at $10^{18}$ keys per second?

> [!SOLUTION] Show solution
>
> 1. The strength of a key is the strength of the weakest algorithm that protects it. AES-256 gives 256 bits, but anyone who breaks the RSA-2048 wrapping reads the key, and NIST's key-management recommendation (SP 800-57) rates RSA-2048 at 112 bits. The design provides 112 bits ([security strength](/crypto-essentials-for-hardware-security#strength)).
> 2. The same recommendation accepts 112 bits only through 2030. A design that must protect data from 2031 onward needs 128 bits, which means wrapping with RSA-3072 or with a 256-bit elliptic curve.
> 3. A key with 40 bits of entropy is one of $2^{40}$ equally likely values, whatever its length, so its strength is 40 bits. Searching them all takes
>
>    $$
>    \frac{2^{40}}{10^{9}\ \text{keys/s}} \approx 1100\ \text{s},
>    $$
>
>    about 18 minutes, and half that on average.
> 4. At 112 bits and $10^{18}$ keys per second, with a year of about $3.16 \times 10^{7}$ seconds:
>
>    $$
>    \begin{aligned}
>    \frac{2^{112}}{10^{18}} &\approx 5.2 \times 10^{15}\ \text{s} \\
>    &\approx 1.6 \times 10^{8}\ \text{years}.
>    \end{aligned}
>    $$
>
> 5. The lesson for hardware is that the random number generator is part of the cryptography. A full-length key from a weak source is a short key, which is why the [key lifecycle](/crypto-essentials-for-hardware-security#lifecycle) starts with a tested entropy source.

### Question 2. How many random IVs may one GCM key use? {#random-ivs}

An AES-GCM engine picks each 96-bit IV at random. NIST requires that the probability of any IV repeating under one key stay at or below $2^{-32}$. (a) Estimate the probability of a repeat after $2^{32}$ messages and show that it meets the requirement. (b) To save metadata, a designer proposes random 64-bit nonces instead. What is the probability of a repeat after $2^{32}$ messages? (c) What does a counter-based IV need from the hardware that a random IV does not?

> [!SOLUTION] Show solution
>
> 1. For $q$ random values out of $N$, the birthday approximation gives $\Pr[\text{repeat}] \approx 1 - e^{-q(q-1)/(2N)}$, which is about $q^2/(2N)$ when it is small ([the birthday bound](/crypto-essentials-for-hardware-security#birthday)).
> 2. With $q = 2^{32}$ and $N = 2^{96}$:
>
>    $$
>    \frac{q^2}{2N} = \frac{2^{64}}{2^{97}} = 2^{-33} \approx 1.2 \times 10^{-10}.
>    $$
>
>    That is half the allowed $2^{-32}$, and it is why SP 800-38D caps random 96-bit IVs at $2^{32}$ messages per key.
> 3. With 64-bit nonces, $N = 2^{64}$ and the exponent is $2^{64}/2^{65} = 1/2$, so
>
>    $$
>    \Pr[\text{repeat}] \approx 1 - e^{-1/2} \approx 0.39.
>    $$
>
>    A repeat is close to a coin flip, and one repeat is enough to break GCM (Question 16).
> 4. A counter never repeats until it wraps, but it must be unique across power cycles. The hardware has to store it in non-volatile memory and advance the stored value before using it, or derive a fresh key at every boot so that the counter may restart. A counter that a brown-out or a glitch rolls back repeats IVs silently ([nonces, IVs and counters](/crypto-essentials-for-hardware-security#nonces)).

### Question 3. Encrypted, but changed {#malleability}

A controller sends commands to a motor driver encrypted with AES-CTR and no MAC. One byte of each command is the speed, and the attacker knows that the current command sets it to `0x10`. Which ciphertext bits must the attacker flip to make the driver read `0xF0`? Which security property fails, and what fixes it?

> [!SOLUTION] Show solution
>
> 1. CTR encrypts by XOR with a keystream: $C = P \oplus K$. Flipping bits $\Delta$ in $C$ flips the same bits in the decrypted $P$, because $(C \oplus \Delta) \oplus K = P \oplus \Delta$.
> 2. The attacker needs $\Delta = \mathtt{0x10} \oplus \mathtt{0xF0} = \mathtt{0xE0}$: flip the top three bits of the ciphertext byte. The keystream is never learned.
> 3. Confidentiality held; integrity of ciphertexts failed. IND-CPA security says nothing about tampering, and every stream mode is malleable in this way ([encryption does not stop tampering](/crypto-essentials-for-hardware-security#integrity)).
> 4. The fix is authenticated encryption, such as AES-GCM or Ascon-AEAD128, or encrypt-then-MAC. The cost is a tag on every message and a MAC computation at both ends. A tag alone does not stop an attacker from resending an old, valid command; that needs a counter inside the authenticated data and a receiver that rejects old counters.

<Quiz id="q1" />

## AES inside out {#aes}

The next four questions are the AES material interviewers ask most: the S-box, the key schedule, and why the classic T-table implementation leaks through the cache.

### Question 4. Why is S(0) equal to 0x63? {#sbox-zero}

The AES S-box is inversion in $\mathrm{GF}(2^8)$ followed by an affine map. Zero has no inverse. What does the S-box do with `0x00`, why is the result `0x63` instead of zero, and why does a hardware designer care about that special case? While you are at the whiteboard, compute $\{57\} \cdot \{13\}$ in the AES field with xtime.

> [!SOLUTION] Show solution
>
> 1. AES defines the inverse of zero as zero. The affine map then takes a byte $b$ to $b \oplus \mathrm{rotl}_1(b) \oplus \mathrm{rotl}_2(b) \oplus \mathrm{rotl}_3(b) \oplus \mathrm{rotl}_4(b) \oplus \mathtt{0x63}$. For $b = 0$ every rotation is zero, so $S(\mathtt{0x00}) = \mathtt{0x63}$ ([SubBytes](/aes-inside-out#sbox)).
> 2. Without the constant, zero would map to itself. Daemen and Rijmen chose the constant so that the S-box has no fixed point, $S(a) = a$, and no opposite fixed point, where $S(a)$ is the complement of $a$.
> 3. The special case matters to hardware because the field inversion is the part that masking schemes protect. Multiplicative masking hides $x$ as $x \cdot r$, and that fails for $x = 0$, whose product is zero for every mask; masked S-box designs must treat zero separately ([masking in hardware](/masking-in-hardware)).
> 4. xtime multiplies by $\{02\}$: shift left one bit, and if the bit shifted out was 1, XOR `0x1b`. Repeating it from $\{57\}$ gives $\{57\}, \{ae\}, \{47\}, \{8e\}, \{07\}$ for $\{01\}, \{02\}, \{04\}, \{08\}, \{10\}$.
> 5. Since $\{13\} = \{01\} \oplus \{02\} \oplus \{10\}$, add the matching rows:
>
>    $$
>    \{57\} \oplus \{ae\} \oplus \{07\} = \{fe\},
>    $$
>
>    the example in FIPS 197. The program in Question 5 builds the S-box from this definition and prints both values ([MixColumns](/aes-inside-out#mixcolumns)).

### Question 5. Round key 10 is the master key {#key-schedule}

A fault attack on the last round of an AES-128 device recovers round key 10. The interviewer asks why the attacker needs nothing more. Explain why one round key gives the master key for AES-128, show the backward step, and say what changes for AES-256.

> [!SOLUTION] Show solution
>
> 1. The AES-128 schedule makes 44 words $w_0, \dots, w_{43}$, and round key $r$ is $w_{4r}, \dots, w_{4r+3}$. Each new word is $w_i = w_{i-4} \oplus t_i$, where $t_i = w_{i-1}$, except when $i$ is a multiple of 4, where $t_i = g(w_{i-1})$ (rotate, S-box, round constant) ([the key schedule](/aes-inside-out#key-schedule)).
> 2. XOR is its own inverse, so $w_{i-4} = w_i \oplus t_i$. Computing $t_i$ needs only $w_{i-1}$. Starting from round key 10 ($w_{40}$ to $w_{43}$), the step for $i = 43$ gives $w_{39} = w_{43} \oplus w_{42}$, then $w_{38}$ and $w_{37}$ follow the same way, and $w_{36} = w_{40} \oplus g(w_{39})$. Each step uses only words already known, so the walk reaches $w_0$ to $w_3$, the master key.
> 3. The program runs the schedule forward from the FIPS 197 example key and then backward from round key 10 alone. The backward loop is the whole attack step:
>
>    ```python id="aes-back"
>    v = [None] * 40 + [list(rk10[4 * j:4 * j + 4]) for j in range(4)]
>    for i in range(43, 3, -1):              # backward: w[i-4] = w[i] ^ t(w, i)
>        v[i - 4] = xor(v[i], t(v, i))
>    print("master key  :", bytes(sum(v[0:4], [])).hex())
>    ```
>
>    ```text id="aes-out"
>    S(00) = 63, S(53) = ed, 57 * 13 = fe
>    round key 10: d014f9a8c9ee2589e13f0cc8b6630ca6
>    master key  : 2b7e151628aed2a6abf7158809cf4f3c
>    ```
>
> 4. AES-256 has an 8-word key, and its recurrence reaches back 8 words: $w_i = w_{i-8} \oplus t_i$. One 4-word round key is only half of the window, so an attack must recover two consecutive round keys, typically by attacking the last two rounds. AES-192 needs 6 consecutive words, one and a half round keys.
> 5. The schedule is invertible on purpose, so that a decryptor can generate round keys backward on the fly. The same property is why [last-round side-channel and fault attacks](/differential-fault-analysis-on-aes) are enough against AES-128.

<details><summary>Full program</summary>

```python id="aes-full"
# GF(2^8) arithmetic, the AES S-box from its definition, and the AES-128 key schedule run backwards.
def gmul(a, b):                         # multiply in GF(2^8) modulo x^8 + x^4 + x^3 + x + 1
    r = 0
    while b:
        if b & 1:
            r ^= a
        a = (a << 1) ^ (0x11B if a & 0x80 else 0)
        b >>= 1
    return r


def sbox(x):                            # field inverse (0 maps to 0), then the affine map
    inv = next((y for y in range(256) if gmul(x, y) == 1), 0)
    rot = lambda v, n: ((v << n) | (v >> (8 - n))) & 0xFF
    return inv ^ rot(inv, 1) ^ rot(inv, 2) ^ rot(inv, 3) ^ rot(inv, 4) ^ 0x63


S = [sbox(x) for x in range(256)]
print(f"S(00) = {S[0]:02x}, S(53) = {S[0x53]:02x}, 57 * 13 = {gmul(0x57, 0x13):02x}")

RCON = [0x01, 0x02, 0x04, 0x08, 0x10, 0x20, 0x40, 0x80, 0x1B, 0x36]
xor = lambda a, b: [x ^ y for x, y in zip(a, b)]


def g(w, i):                            # RotWord, SubWord, then XOR the round constant
    w = w[1:] + w[:1]
    return [S[w[0]] ^ RCON[i]] + [S[b] for b in w[1:]]


def t(w, i):                            # what is XORed into word i - 4 to make word i
    return g(w[i - 1], i // 4 - 1) if i % 4 == 0 else w[i - 1]


key = bytes.fromhex("2b7e151628aed2a6abf7158809cf4f3c")
w = [list(key[4 * j:4 * j + 4]) for j in range(4)]
for i in range(4, 44):                  # forward: w[i] = w[i-4] ^ t(w, i)
    w.append(xor(w[i - 4], t(w, i)))
rk10 = bytes(sum(w[40:44], []))
print("round key 10:", rk10.hex())

v = [None] * 40 + [list(rk10[4 * j:4 * j + 4]) for j in range(4)]
for i in range(43, 3, -1):              # backward: w[i-4] = w[i] ^ t(w, i)
    v[i - 4] = xor(v[i], t(v, i))
print("master key  :", bytes(sum(v[0:4], [])).hex())
```

</details>

### Question 6. How much of the key does a T-table leak? {#ttable-bits}

A T-table AES uses four tables of 1 KiB, each starting at a cache-line boundary. A spy process learns which cache line each first-round lookup touches. (a) How many key bits does it learn per key byte, and in total, with 64-byte lines? (b) With 32-byte and with 128-byte lines? (c) The last round uses a 256-byte S-box table. How many bits of its index does one last-round lookup reveal with 64-byte lines? (d) After the first-round attack with 64-byte lines, how large is the remaining key search, and how long would it take at $10^{9}$ keys per second?

> [!SOLUTION] Show solution
>
> 1. Entry $x$ of a table of 4-byte words sits at byte offset $4x$. With 64-byte lines it lies in line $\lfloor 4x/64 \rfloor = \lfloor x/16 \rfloor$, the upper 4 bits of the index. In round 1 the index is $p_i \oplus k_i$ with $p_i$ known, so the line gives the upper 4 bits of $k_i$ ([T-tables](/aes-inside-out#ttables)).
> 2. In general a table of 1024 bytes spans $1024/B$ lines of $B$ bytes, and the line reveals $\log_2(1024/B)$ bits. For 64-byte lines that is $\log_2 16 = 4$ bits per byte, and 64 bits for all 16 key bytes.
> 3. With 32-byte lines the table spans 32 lines and leaks 5 bits per byte, 80 in total. With 128-byte lines it spans 8 lines and leaks 3 bits per byte, 48 in total. Longer lines leak less, and any table that spans more than one line leaks something.
> 4. A 256-byte table spans $256/64 = 4$ lines, so a lookup reveals $\log_2 4 = 2$ bits of its index. Shrinking the table reduces the leak without removing it.
> 5. After the first round, $128 - 64 = 64$ key bits remain unknown: $2^{64}$ keys, which at $10^{9}$ keys per second take $2^{64}/10^{9} \approx 1.8 \times 10^{10}$ seconds, about 580 years. The attacker does not search, though. Osvik, Shamir and Tromer (CT-RSA 2006) recovered the rest from second-round lookups whose indices mix several key bytes, and reported extracting a full disk-encryption key after 800 writes to the encrypted partition, from 65 ms of measurements ([cache attack classes](/cache-attack-classes)).

### Question 7. Closing the T-table leak, and the price {#ttable-defences}

You maintain an AES library for three targets: a server processor with AES instructions, a RISC-V microcontroller without crypto extensions but with a data cache, and an FPGA design that must encrypt a sensor stream. For each, give the defence against the leak of Question 6 and its cost. Why is "load the whole table before every block" a weak answer?

> [!SOLUTION] Show solution
>
> 1. **Server: use the instructions.** AES-NI performs a whole round in one instruction on a register, with no table and a latency that does not depend on the data. It is also the fastest option, so the cost is only discipline: the key expansion and the GHASH multiplication of GCM must also use constant-time instructions, and power analysis remains possible on a device the attacker can measure (Question 21).
> 2. **Microcontroller: bitslice.** Bitslicing computes the S-box as a Boolean circuit on registers that hold one bit of many bytes, so every input runs the same instructions. Käsper and Schwabe (CHES 2009) processed 8 blocks in parallel and reported 7.59 cycles per byte for bitsliced AES-CTR against 10.60 for table-based code on an Intel Core 2 ([bitslicing](/aes-inside-out#bitsliced)). On a 32-bit microcontroller without wide vector registers the picture reverses: Schwabe and Stoffelen (SAC 2016) measured constant-time bitsliced AES-128-CTR on a Cortex-M4 at about 101 cycles per byte against about 33 for table-based code, roughly three times slower. The cost is speed on small cores, and the need for many independent blocks: CTR and other parallel modes benefit, while CBC encryption or a single block wastes most of the lanes.
> 3. **FPGA: a hardware core.** The S-box becomes logic or a small ROM beside the datapath, so no address depends on the key and there is no cache. The cost is area: Moradi and colleagues (EUROCRYPT 2011) reported an 8-bit serial AES-128 in 2400 GE taking 226 cycles per block, and their threshold-implementation version, which also resists first-order power analysis, at 11031 GE ([AES in hardware](/aes-inside-out#hardware)).
> 4. **Why preloading is weak.** Touching every line of the table before each block makes all lines present when the encryption starts, so a spy that probes only after the encryption sees nothing. A spy that evicts lines during the encryption, or that interrupts it, or that measures its total time, still sees which lines were reloaded. Preloading costs 64 extra loads for 4 KiB of tables and still leaves the leak open.
> 5. The general rule an interviewer wants to hear: remove secret-dependent addresses and branches entirely, preferring instructions, then bitslicing, then hardware. Hiding them is weaker than removing them.

<Quiz id="q2" />

## Public-key operations {#public-key}

Public-key questions start from small numbers that you can compute by hand and end with the leak each optimisation brings. The toy parameters below are insecure and serve only for checking by hand; real keys are RSA-2048 or RSA-3072 and 256-bit curves.

### Question 8. Read the exponent off a trace {#sm-trace}

A device computes $x^d \bmod n$ with left-to-right square-and-multiply. It starts from 1 and, for every bit of $d$ from the top, squares, then multiplies by $x$ if the bit is 1. A power trace shows the operation sequence S M S M S S M S. What is $d$? How many operations does an exponent of 2048 bits with 1024 one bits take?

> [!SOLUTION] Show solution
>
> 1. Every bit starts with a squaring. An S followed by an M is a 1 bit, and an S followed by another S, or by the end of the trace, is a 0 bit ([square-and-multiply](/public-key-operations-in-hardware#square-and-multiply)).
> 2. Split the trace into groups: SM, SM, S, SM, S. The bits are 1, 1, 0, 1, 0, so $d = \mathtt{0b11010} = 26$.
> 3. Check by following the exponent of $x$ in the accumulator: a squaring doubles it and a multiplication adds one, giving 0, 1, 2, 3, 6, 12, 13 and 26.
> 4. An exponent of 2048 bits takes 2048 squarings and one multiplication per one bit, 1024 here, so 3072 operations.
> 5. The trace can be read because squarings and multiplications look different: they run for different times or follow different code paths, and the multiplication always reads the same operand $x$. This is simple power analysis, the subject of [its own chapter](/simple-power-analysis). Figure 1 shows the split.

![Top row: the trace S M S M S S M S as eight boxes, grouped under braces into SM, SM, S, SM and S, labelled with the bits 1, 1, 0, 1, 0, which give d = 26. Bottom row: a Montgomery ladder on the same five bits, drawn as five identical pairs of boxes, one addition and one doubling per bit, so the groups are all the same and the bits cannot be read off.](figures/sm-trace.svg)

*Figure 1. Square-and-multiply shows its bits in the sequence of operations; the Montgomery ladder performs the same pair for every bit.*

### Question 9. Decrypt with the CRT, and estimate the speed-up {#crt}

Take toy RSA with $p = 23$, $q = 11$ and $e = 17$. Find $d$, encrypt $m = 42$, and decrypt with the Chinese remainder theorem using Garner's recombination. Then estimate how much faster CRT decryption is than one full exponentiation for RSA-2048.

> [!SOLUTION] Show solution
>
> 1. $n = pq = 253$ and $\varphi(n) = 22 \cdot 10 = 220$. The private exponent is $d = 17^{-1} \bmod 220 = 13$, since $17 \cdot 13 = 221 = 220 + 1$.
> 2. The ciphertext is $c = 42^{17} \bmod 253 = 136$.
> 3. The CRT exponents are $d_p = d \bmod 22 = 13$ and $d_q = d \bmod 10 = 3$, and $q_{\text{inv}} = q^{-1} \bmod p = 21$, since $11 \cdot 21 = 231 = 10 \cdot 23 + 1$.
> 4. Two half-size exponentiations: $m_p = 136^{13} \bmod 23 = 19$ and $m_q = 136^{3} \bmod 11 = 9$.
> 5. Garner's step: $h = q_{\text{inv}}(m_p - m_q) \bmod p = 21 \cdot 10 \bmod 23 = 3$, and $m = m_q + hq = 9 + 33 = 42$.
>
>    ```python id="rsa-core"
>    dp, dq, qinv = d % (p - 1), d % (q - 1), pow(q, -1, p)
>    mp, mq = pow(c, dp, p), pow(c, dq, q)       # two half-size exponentiations
>    h = qinv * (mp - mq) % p                    # Garner: m = mq + h * q
>    print(f"dp = {dp}, dq = {dq}, qinv = {qinv}, mp = {mp}, mq = {mq}, h = {h}, m = {mq + h * q}")
>    ```
>
>    ```text id="rsa-out"
>    n = 253, phi = 220, d = 13, c = 136
>    dp = 13, dq = 3, qinv = 21, mp = 19, mq = 9, h = 3, m = 42
>    s = 168, faulty s' = 146, s'^e mod n = 174
>    gcd(s'^e - m, n) = 11
>    ```
>
> 6. The speed-up: a schoolbook multiplication of $k$-bit numbers costs about $k^2$ word operations, and an exponentiation with a $k$-bit exponent needs about $k$ multiplications, so it costs about $k^3$. CRT replaces one exponentiation of size $k$ by two of size $k/2$:
>
>    $$
>    2\left(\frac{k}{2}\right)^3 = \frac{k^3}{4},
>    $$
>
>    about 4 times faster. For RSA-2048 that is two exponentiations modulo 1024-bit primes ([CRT decryption](/public-key-operations-in-hardware#crt)).
> 7. The last two lines of output belong to Question 10.

<details><summary>Full program</summary>

```python id="rsa-full"
# Toy RSA (insecure sizes, for hand checking): CRT decryption with Garner's step, and one faulty CRT signature.
from math import gcd

p, q, e = 23, 11, 17
n, phi = p * q, (p - 1) * (q - 1)
d = pow(e, -1, phi)
m = 42
c = pow(m, e, n)
print(f"n = {n}, phi = {phi}, d = {d}, c = {c}")

dp, dq, qinv = d % (p - 1), d % (q - 1), pow(q, -1, p)
mp, mq = pow(c, dp, p), pow(c, dq, q)       # two half-size exponentiations
h = qinv * (mp - mq) % p                    # Garner: m = mq + h * q
print(f"dp = {dp}, dq = {dq}, qinv = {qinv}, mp = {mp}, mq = {mq}, h = {h}, m = {mq + h * q}")

sp, sq = pow(m, dp, p), pow(m, dq, q)       # sign m with CRT: s = m^d mod n
s = sq + (qinv * (sp - sq) % p) * q
bad = (sp + 1) % p                          # a fault corrupts only the mod-p half
s_bad = sq + (qinv * (bad - sq) % p) * q
print(f"s = {s}, faulty s' = {s_bad}, s'^e mod n = {pow(s_bad, e, n)}")
print(f"gcd(s'^e - m, n) = {gcd(pow(s_bad, e, n) - m, n)}")
```

</details>

### Question 10. One wrong signature: the Bellcore attack and its defence {#bellcore}

The same toy key signs $m = 42$ with the CRT, so the correct signature is $s = 168$. A voltage glitch corrupts only the half computed modulo $p$, and the device releases the faulty signature $s' = 146$. Show how the attacker factors $n$. Then give the standard defence and estimate its cost for RSA-2048 with $e = 65537$.

> [!SOLUTION] Show solution
>
> 1. The fault changed only the mod-$p$ half, so $s' \equiv s \pmod q$ but $s' \not\equiv s \pmod p$. Raising to $e$ gives $s'^e \equiv m \pmod q$ and $s'^e \not\equiv m \pmod p$, so $q$ divides $s'^e - m$ and $p$ does not.
> 2. The program computes $s'^e \bmod n = 174$, and $174 - 42 = 132 = 12 \cdot 11$. Since $n = 253 = 11 \cdot 23$, $\gcd(132, 253) = 11 = q$, and $p = 253/11 = 23$. One faulty signature and the message factor the modulus.
> 3. Boneh, DeMillo and Lipton described the attack in 1997 using a correct and a faulty signature of the same message: here $\gcd(s - s', n) = \gcd(22, 253) = 11$ as well. The variant above, which needs only the faulty signature and the message, is due to Lenstra. Figure 2 shows where the fault enters ([why CRT is the favourite fault target](/public-key-operations-in-hardware#crt); the full treatment is in [fault attacks on RSA](/fault-attacks-on-rsa-and-ecc)).
> 4. **Defence: verify before release.** Compute $s^e \bmod n$ and compare it with $m$ (or the padded message); output nothing if they differ.
> 5. **Cost.** With $e = 65537 = 2^{16} + 1$, verification is 16 squarings and one multiplication, 17 multiplications modulo $n$. Signing is two exponentiations with 1024-bit exponents, about $1024 + 512 = 1536$ half-size multiplications each, and a half-size multiplication costs about a quarter of a full one:
>
>    $$
>    \frac{2 \times 1536}{4} = 768
>    $$
>
>    full-size multiplications, so the check adds about $17/768 \approx 2.2\%$.
> 6. **Limits.** An attacker with two synchronised glitches can corrupt the signature and then skip the comparison. Protected implementations therefore compare redundantly, or use infective computation, which makes a faulty result useless instead of withholding it.

![Top: the ciphertext c = 136 splits into two branches, c to the power 13 mod 23 giving 19 and c to the power 3 mod 11 giving 9; Garner's step recombines them into m = 42. Bottom: signing m = 42 the same way, a fault strikes the mod-23 branch; the faulty signature 146 is still right modulo 11, so the gcd of 146 to the 17th minus 42 with 253 is 11, a factor of n.](figures/crt-fault.svg)

*Figure 2. CRT decryption in two halves, and how a fault in one half exposes the other prime.*

### Question 11. Where Montgomery multiplication leaks, and how to stop it {#montgomery}

Montgomery multiplication with $N = 13$ and $R = 16$: compute $N'$, then $\mathrm{REDC}(7 \cdot 10)$ and $\mathrm{REDC}(11 \cdot 12)$. Which one needs the final subtraction? Why did timing attacks on RSA care about that subtraction, and how do constant-time implementations remove it?

> [!SOLUTION] Show solution
>
> 1. $N' = -N^{-1} \bmod R$. Since $13 \cdot 5 = 65 = 4 \cdot 16 + 1$, $N^{-1} \bmod 16 = 5$ and $N' = 16 - 5 = 11$ ([Montgomery multiplication](/public-key-operations-in-hardware#montgomery)).
> 2. $\mathrm{REDC}(T)$ computes $m = (T \bmod R) N' \bmod R$ and $t = (T + mN)/R$, which is exact because $T + mN \equiv 0 \pmod R$. If $t \ge N$ it subtracts $N$ once.
> 3. For $T = 70$: $m = 6 \cdot 11 \bmod 16 = 2$ and $t = (70 + 26)/16 = 6$, below 13, so the result is 6 without a subtraction.
> 4. For $T = 132$: $m = 4 \cdot 11 \bmod 16 = 12$ and $t = (132 + 156)/16 = 18$, which is at least 13, so the result is $18 - 13 = 5$ after the extra subtraction.
> 5. Over all 169 products of two residues, 20 need the subtraction:
>
>    ```python id="redc-core"
>    def redc(T):                            # T * R^-1 mod N for 0 <= T < N * R
>        m = (T % R) * Np % R                # low bits only: a mask and a multiply in hardware
>        t = (T + m * N) // R                # exact: T + m * N = 0 (mod R), so this is a shift
>        return (t - N, True) if t >= N else (t, False)
>    ```
>
>    ```text id="redc-out"
>    N' = 11
>    REDC(7 * 10 = 70) = 6, extra subtraction: False, expected 6
>    REDC(11 * 12 = 132) = 5, extra subtraction: True, expected 5
>    20 of 169 products need the extra subtraction
>    ```
>
> 6. Whether the subtraction happens depends on the operands, and it takes time. Kocher's 1996 timing attack exploited such data-dependent steps. Schindler (CHES 2000) showed that with CRT the frequency of extra subtractions in the mod-$p$ multiplications depends on how close the chosen ciphertext is to a multiple of $p$, so timing many ciphertexts reveals $p$. Brumley and Boneh (USENIX Security 2003) ran this attack against OpenSSL across a local network.
> 7. **Defences and their cost.** Compute $t - N$ every time and select the result with a mask derived from the borrow: one subtraction and a select per multiplication, with no branch. Or choose $R > 4N$, which keeps every intermediate result below $2N$ so the subtraction is never needed during the exponentiation, as Walter observed in 1999: the cost is one extra word of operand width. Blinding the input, decrypting $c \cdot r^e$ for a random $r$ and dividing by $r$ afterwards, stops the attacker from choosing operands, for two extra multiplications per decryption plus two squarings to update the blinding pair, negligible next to the thousands of multiplications of the exponentiation.

<details><summary>Full program</summary>

```python id="redc-full"
# Montgomery reduction on a toy modulus, and how often its final subtraction happens.
N, R = 13, 16                           # R = 2^4 > N and gcd(R, N) = 1
Np = -pow(N, -1, R) % R                 # N' with N * N' = -1 (mod R)


def redc(T):                            # T * R^-1 mod N for 0 <= T < N * R
    m = (T % R) * Np % R                # low bits only: a mask and a multiply in hardware
    t = (T + m * N) // R                # exact: T + m * N = 0 (mod R), so this is a shift
    return (t - N, True) if t >= N else (t, False)


print(f"N' = {Np}")
for a, b in [(7, 10), (11, 12)]:
    r, sub = redc(a * b)
    print(f"REDC({a} * {b} = {a * b}) = {r}, extra subtraction: {sub}, "
          f"expected {a * b * pow(R, -1, N) % N}")
subs = sum(redc(a * b)[1] for a in range(N) for b in range(N))
print(f"{subs} of {N * N} products need the extra subtraction")
```

</details>

### Question 12. Is the Montgomery ladder leak-free? {#ladder}

True or false: the Montgomery ladder removes all side-channel leakage from elliptic-curve scalar multiplication. Then compare its cost with double-and-add for a 256-bit scalar, and explain why it is preferred over double-and-add-always.

> [!SOLUTION] Show solution
>
> 1. **False.** The ladder (Joye and Yen, CHES 2002) keeps two points $R_0 = \mathcal{O}$ and $R_1 = P$ and, for every bit $b$ from the top, sets $R_{1-b} \leftarrow R_0 + R_1$ and $R_b \leftarrow 2R_b$. Every bit performs one addition and one doubling in the same order, so the sequence of operations no longer shows the bits as in Question 8 ([the Montgomery ladder](/public-key-operations-in-hardware#ladder)).
> 2. **What still leaks.** Which register is doubled depends on $b$. If the code branches on $b$, or indexes memory with it, the branch predictor and the cache see the bit. The usual fix is a constant-time conditional swap with a mask, but the mask's Hamming weight can still show in power. The field arithmetic underneath must be constant time too (Question 11), and the intermediate points must be randomised, with projective coordinates or scalar blinding, against differential power analysis.
> 3. **Cost.** Double-and-add on a 256-bit scalar with about 128 one bits takes 256 doublings and about 128 additions, 384 point operations. The ladder takes 256 of each, 512, about 1.33 times as many. On Montgomery curves the ladder can work with $x$-coordinates only, and X25519 uses it for exactly that reason, so in practice it is both regular and fast.
> 4. **Against double-and-add-always.** That variant also adds when the bit is 0 and throws the result away. A fault injected into a dummy addition leaves the output correct, so an attacker who faults one addition and checks whether the result changed learns the bit; this is a safe-error attack. The ladder uses every result it computes, so any fault corrupts the output.

### Question 13. Why is reusing an ECDSA nonce fatal? {#ecdsa-nonce}

Two ECDSA signatures, $(r, s_1)$ on hash $z_1$ and $(r, s_2)$ on hash $z_2$, have the same $r$. Show how to recover the private key $d$. What if the nonces never repeat but a few of their top bits are predictable, and what is the standard defence?

> [!SOLUTION] Show solution
>
> 1. ECDSA signs with $s = k^{-1}(z + r d) \bmod n$, where $k$ is the nonce, $r$ is the $x$-coordinate of $kG$ and $n$ is the group order. The same $r$ means the same $k$ ([ECDSA nonces](/public-key-operations-in-hardware#ecdsa)).
> 2. Subtract the two equations: $s_1 - s_2 = k^{-1}(z_1 - z_2)$, so
>
>    $$
>    k = \frac{z_1 - z_2}{s_1 - s_2} \bmod n.
>    $$
>
> 3. Then $d = (s_1 k - z_1)\, r^{-1} \bmod n$. Two signatures and two hashes give the key, with no search.
> 4. **Partial leaks.** If an attacker knows a few top bits of each nonce, each signature gives a linear equation in $d$ with a small unknown, an instance of Boneh and Venkatesan's hidden number problem. Lattice reduction solves it once enough signatures are collected. Timing leaks that reveal the length of the nonce, such as a loop that skips leading zero bits, give exactly this kind of bias, which is why [cache attacks on public-key code](/cache-attacks-on-public-key-code) can recover ECDSA keys.
> 5. **Defence.** Derive $k$ deterministically from the key and the message with HMAC-DRBG (RFC 6979), so it never repeats and has no bias from a bad generator; the cost is a few HMAC computations per signature. Deterministic signing makes one fault attack easier, because a faulty and a correct signature of the same message share $k$. Hardened implementations therefore mix fresh randomness into the derivation, a hedged nonce.

<Quiz id="q3" />

<Quiz id="q4" />

## Cipher modes for memory and storage {#modes}

Memory encryption is where interviewers test modes, because memory forces every trade-off at once: random access, latency, metadata and data that changes in place.

### Question 14. A counter that repeats on a zeroed page {#ctr-reuse}

A memory-encryption engine uses AES-CTR with the physical address as the counter and keeps no write counter. The operating system zeroes a page, and later a secret is written to the same line. An attacker who can read DRAM saw both ciphertexts. In one byte, the zeroed line encrypted to `0x5a` and the secret to `0x18`. What is the secret byte, and how should the engine be fixed?

> [!SOLUTION] Show solution
>
> 1. The same address gives the same counter block and therefore the same keystream byte $K$. The zeroed line encrypts to $C_1 = 0 \oplus K = K$, so the attacker reads the keystream directly: $K = \mathtt{0x5a}$.
> 2. The secret is $P = C_1 \oplus C_2 = \mathtt{0x5a} \oplus \mathtt{0x18} = \mathtt{0x42}$.
> 3. In general $C_1 \oplus C_2 = P_1 \oplus P_2$ whenever a keystream repeats, so any known plaintext at that address reveals the other one. Zeroed pages, page tables and code make known plaintext common in memory ([nonce reuse in CTR](/cipher-modes-for-memory-and-storage#ctr-reuse)). Figure 3 shows the cancellation.
> 4. **Fix.** Form the counter from the address and a per-line version that increments on every write, so no counter block repeats. The cost is metadata (a version for every line, which split-counter designs shrink to a few bits per line) and a version fetch on every miss. Versions in DRAM can be rolled back by the same attacker, so they need integrity protection, usually a tree of MACs ([memory integrity](/memory-integrity-and-replay-protection)). The alternative is XTS, which needs no counter at all but is deterministic (Question 15).

![Left: CTR with a repeated counter. The same counter block goes through AES twice and gives the same keystream K = 0x5a; plaintext 0x00 gives ciphertext 0x5a and plaintext 0x42 gives 0x18, and XORing the two ciphertexts cancels K and leaves the secret byte 0x42 on its own. Right: GCM with a repeated nonce. Both tags are a GHASH value XOR the same mask E_K(J0); XORing the tags cancels the mask and leaves a polynomial in the hash key H with known coefficients.](figures/nonce-reuse.svg)

*Figure 3. A repeated nonce cancels the keystream in CTR and the tag mask in GCM.*

### Question 15. What XTS gives memory, and what it does not {#xts}

True or false, with reasons: (a) XTS detects tampering. (b) The same plaintext written twice to the same address produces the same ciphertext. (c) A ciphertext block copied to another address decrypts to the original plaintext. Then explain why memory engines use XTS or CTR and avoid CBC.

> [!SOLUTION] Show solution
>
> 1. **(a) False.** XTS is length-preserving and adds no tag. A changed ciphertext block decrypts to 16 bytes of unpredictable garbage, and nothing reports it. An old ciphertext replayed at the same address decrypts correctly to the old value ([XTS](/cipher-modes-for-memory-and-storage#xts-limits)).
> 2. **(b) True.** XTS is deterministic for a fixed key and tweak, and the tweak comes from the address. An observer of DRAM sees when the value at an address returns to an earlier value. Li and colleagues (USENIX Security 2021) used this ciphertext side channel against AMD SEV, whose memory encryption depends only on the key and the physical address: by watching the ciphertext of register values saved in guest memory, they recovered keys from constant-time cryptographic code.
> 3. **(c) False.** The tweak is the encryption of the block's address, so the same ciphertext at another address decrypts under a different tweak to garbage. XTS stops relocation, but it does not stop replay at the same address.
> 4. **Why not CBC.** CBC encryption is sequential: each 16-byte block needs the previous ciphertext block, so a 64-byte line costs four AES latencies in a row, and changing one block changes every later block of the line. It also needs an IV per line; a stored IV is metadata, and an IV derived from the address makes CBC as deterministic as XTS. XTS encrypts all blocks of a line in parallel with no metadata. CTR can even compute the keystream while the DRAM read is in flight, hiding the AES latency, at the price of a counter per line (Question 14).

### Question 16. Why does GCM nonce reuse leak the authentication key? {#gcm-reuse}

An AES-GCM engine repeats a nonce for two messages. Besides the keystream reuse of Question 14, what happens to authentication? Explain why the attacker can then forge, and give two defences with their costs.

> [!SOLUTION] Show solution
>
> 1. A GCM tag is $T = \mathrm{GHASH}_H(A, C) \oplus E_K(J_0)$, where $H = E_K(0^{128})$ is fixed for the key and $J_0$ depends only on the nonce. With the same nonce, the mask $E_K(J_0)$ is the same and cancels:
>
>    $$
>    \begin{aligned}
>    T_1 \oplus T_2 = {} & \mathrm{GHASH}_H(A_1, C_1) \\
>    & \oplus \mathrm{GHASH}_H(A_2, C_2).
>    \end{aligned}
>    $$
>
> 2. GHASH evaluates a polynomial in $H$ whose coefficients are the 128-bit blocks of the data and the length block: $X_1 H^m \oplus X_2 H^{m-1} \oplus \dots \oplus X_m H$ in $\mathrm{GF}(2^{128})$. The equation above is therefore a known polynomial with $H$ among its roots. A polynomial of degree $m$ has at most $m$ roots, root finding over a finite field is efficient, and a third message under the same nonce picks out the right one. Joux pointed this out to NIST in 2006 and called it the forbidden attack ([GCM](/cipher-modes-for-memory-and-storage#gcm-reuse)).
> 3. With $H$ known, the attacker computes $E_K(J_0) = T_1 \oplus \mathrm{GHASH}_H(A_1, C_1)$ and can tag any message under the repeated nonce. Worse, $H$ is the same for every nonce under the key, so the attacker can change any observed ciphertext while keeping its GHASH value, and the original tag still verifies.
> 4. **Defence 1: never repeat.** A non-volatile counter, or a fresh key per boot (Question 2). The cost is non-volatile writes, or key-establishment work at boot.
> 5. **Defence 2: a misuse-resistant mode.** AES-GCM-SIV (RFC 8452) derives the IV for encryption from a MAC of the message, so a repeated nonce reveals only whether two messages were identical. The cost is two passes over the data: the whole message must be read before encryption can start, which adds latency and buffering in a streaming engine.

<Quiz id="q5" />

## Hashes, MACs and lightweight AEAD {#macs}

These three questions test whether you know why the standard constructions look the way they do, and how short a tag may be in a memory system.

### Question 17. What is wrong with SHA-256(key ‖ message)? {#length-extension}

A firmware updater authenticates images with $\text{tag} = \text{SHA-256}(k \,\|\, m)$, where $k$ is a 16-byte key. The attacker sees a 20-byte toy image $m$ and its tag. Explain the length-extension attack, compute the padding the attacker must include, and explain why HMAC is immune.

> [!SOLUTION] Show solution
>
> 1. SHA-256 is a Merkle-Damgård hash: it pads the input to whole 64-byte blocks and passes a 32-byte chaining value from block to block, and the digest is the final chaining value. The tag is therefore the complete internal state after $k \,\|\, m \,\|\, \text{pad}$. The attacker loads it as the chaining value and keeps hashing a suffix $m'$, which gives $\text{SHA-256}(k \,\|\, m \,\|\, \text{pad} \,\|\, m')$ without knowing $k$ ([Merkle-Damgård and SHA-2](/hashes-macs-and-lightweight-aead#merkle-damgard); [length extension](/hashes-macs-and-lightweight-aead#length-extension)).
> 2. The attacker needs only the length of $k \,\|\, m$, which is $16 + 20 = 36$ bytes. SHA-256 appends the byte `0x80`, then zero bytes, then the message length in bits as an 8-byte number, so that the total is a multiple of 64. Here $36 + 1 + 8 = 45$, so 19 zero bytes follow, the padding is 28 bytes, and the length field holds $36 \times 8 = 288$.
> 3. The forged image is $m \,\|\, \text{pad} \,\|\, m'$, of $20 + 28 = 48$ bytes plus the suffix, and the device computes exactly the attacker's tag for it.
> 4. HMAC computes $H\big((k \oplus \text{opad}) \,\|\, H((k \oplus \text{ipad}) \,\|\, m)\big)$, with the key padded to 64 bytes, ipad the byte `0x36` repeated and opad the byte `0x5c` repeated. Extending the inner hash gives the attacker an inner digest, but the tag is the outer hash of that digest under the key again, and computing it needs $k$ ([HMAC](/hashes-macs-and-lightweight-aead#hmac)). The cost is three extra compression-function calls: the ipad key block, the opad key block, and the outer block that hashes the 32-byte inner digest. A hardware HMAC engine saves the state after the two key blocks once per key, which leaves one extra call per message.
> 5. Sponge hashes such as SHA-3 and Ascon-Hash256 do not have this weakness: their output reveals only part of the state, and the hidden part, the capacity, is what an extension would need.

### Question 18. How short may a memory MAC be? {#tag-length}

Intel's SGX memory encryption engine stores a 56-bit MAC for each 64-byte line. (a) What is the chance that one forged line passes the check? (b) An attacker gets $2^{20}$ attempts over the life of a device. What is the chance of at least one success, and what would it be with 32-bit tags? (c) Why do memory systems accept tags this short when network protocols use 128 bits?

> [!SOLUTION] Show solution
>
> 1. For a MAC that behaves like a random function, a guessed tag is right with probability $2^{-56} \approx 1.4 \times 10^{-17}$ ([tag truncation](/hashes-macs-and-lightweight-aead#tag-truncation)).
> 2. By the union bound, $q$ attempts succeed with probability at most $q \cdot 2^{-t}$:
>
>    $$
>    \begin{aligned}
>    t = 56:&\quad 2^{20} \cdot 2^{-56} = 2^{-36} \\
>    &\quad \approx 1.5 \times 10^{-11}, \\
>    t = 32:&\quad 2^{20} \cdot 2^{-32} = 2^{-12} \\
>    &\quad \approx 2.4 \times 10^{-4}.
>    \end{aligned}
>    $$
>
>    A 32-bit tag fails about once in 4096 such lifetimes, which is too often for a security boundary.
> 3. Memory tags are checked online only. The attacker cannot test a guess offline; each guess is a tampered line that the engine reads and verifies. Gueron's description of the engine (2016) specifies that a failed check locks the memory controller until the machine is reset, so every attempt costs a reboot.
> 4. Short tags save metadata on every line: 56 bits per 512-bit line is about 10.9% extra memory and traffic, against 25% for a 128-bit tag.
> 5. Polynomial MACs such as GHASH lose more than this simple count when truncated, because a forger can aim at many tag values at once. NIST's GCM recommendation (SP 800-38D) therefore allows 32-bit and 64-bit GCM tags only for special applications with limits on message length and on the number of times the decryption function may be invoked under one key ([GCM tag length](/cipher-modes-for-memory-and-storage#tag-length)).

### Question 19. Ascon and Carter-Wegman MACs in small hardware {#ascon}

True or false: Ascon is a block cipher. Then explain how Ascon-AEAD128 processes a message, why it suits a small chip, and why Carter-Wegman MACs such as GHASH and Poly1305 are fast in hardware.

> [!SOLUTION] Show solution
>
> 1. **False.** Ascon is built on a fixed 320-bit permutation used in a duplex sponge, with no block cipher and no key schedule. The state is five 64-bit words ([Ascon](/hashes-macs-and-lightweight-aead#ascon)).
> 2. **Processing.** Initialisation loads the key, the nonce and a constant and applies 12 rounds of the permutation. Associated data and then plaintext are absorbed 128 bits at a time, each block XORed into the outer part of the state (the rate), with 8 rounds between blocks; the XOR with the plaintext is also the ciphertext. Finalisation applies 12 rounds and outputs a 128-bit tag. The inner $320 - 128 = 192$ bits, the capacity, are never output, and that is where the security comes from.
> 3. **Why it suits small hardware.** One permutation datapath serves encryption, decryption and hashing, and decryption does not need an inverse permutation. The S-box has 5 bits and is applied to all 64 bit positions of the five words at once with a handful of bitwise operations, so it is bitsliced by design and constant time in software. NIST standardised Ascon for constrained devices in SP 800-232 (2025).
> 4. **Carter-Wegman.** A [Carter-Wegman MAC](/hashes-macs-and-lightweight-aead#carter-wegman) is $h_{K_1}(m)$ combined with a pad, by XOR in GHASH and by addition modulo $2^{128}$ in Poly1305, where $h$ is a universal hash and the pad comes from a pseudorandom function of the nonce. GHASH and Poly1305 evaluate a polynomial by Horner's rule, one multiplication and one addition per block. GHASH works in $\mathrm{GF}(2^{128})$, where the multiplier is an array of AND and XOR cells with no carries, so hardware processes one block per cycle with a single multiplier. Poly1305 works modulo the prime $2^{130} - 5$, which needs an integer multiplier with carries, but reduction modulo that prime is only a shift, a multiply by 5 and an add.
> 5. **Price.** The pad must never repeat (Question 16), and truncated polynomial tags lose more than a factor of $2^{-t}$ per attempt (Question 18).

<Quiz id="q6" />

## Crypto in the instruction set and in accelerators {#isa}

Interviewers for processor teams ask what the crypto instructions actually compute, what their timing guarantees cover, and why an accelerator with its own key path is different from an instruction.

### Question 20. Count the AES instructions {#aes-insns}

On RV64 with the Zkne extension, `aes64esm rd, rs1, rs2` takes the 128-bit state in two registers and returns 64 bits of the next state after ShiftRows, SubBytes and MixColumns; `aes64es` does the same without MixColumns. How many of these instructions does one AES-128 block take, and how many XORs for the round keys? Compare with RV32 Zkne, whose `aes32esmi` handles one byte, and with AES-NI. Why does RV64 split a round across two instructions?

> [!SOLUTION] Show solution
>
> 1. One instruction produces one 64-bit half of the next state; swapping the two source registers gives the other half. A round therefore takes 2 instructions: 9 rounds of `aes64esm` give 18, and the last round, which has no MixColumns, takes 2 `aes64es`, for 20 in all ([RISC-V scalar crypto](/crypto-instructions-and-accelerators#rv64-aes)).
> 2. AddRoundKey is a separate XOR of each 64-bit half: 11 round keys (the initial one and one per round) times 2 gives 22 XORs, so 42 instructions per block besides loading the round keys.
> 3. On RV32, `aes32esmi` takes one byte of the state, applies the S-box and its MixColumns contribution, and XORs the result into an accumulator. Four of them build one 32-bit output word, so a round takes 16 and the block takes 160 (the last round uses `aes32esi`, which omits MixColumns). Starting each accumulator from a round-key word adds the key for free, leaving only the 4 XORs of the initial AddRoundKey.
> 4. AES-NI works on a 128-bit register and includes AddRoundKey: `aesenc` 9 times, `aesenclast` once, and one XOR for the initial key, 11 instructions.
> 5. **Why split on RV64.** A RISC-V instruction reads at most two registers and writes one 64-bit register, and the scalar crypto extension adds no wider state. The 128-bit result cannot be written by one instruction, so the designers (Marshall and colleagues, HASP 2020) made each instruction compute one half from the full input.
> 6. All of these remove the table lookups, so the cache leak of Question 6 disappears, and the Zkt extension lets an implementation declare that their latency does not depend on the data.

### Question 21. Does AES-NI remove power leakage? {#dit}

True or false: once AES runs on AES-NI, Zkne or Arm's AESE and AESMC, the implementation leaks nothing. Then explain what Arm's DIT bit, Intel's DOITM and RISC-V's Zkt promise, and what they cost.

> [!SOLUTION] Show solution
>
> 1. **False.** The instructions remove secret-dependent addresses and run in constant time, which closes the cache and timing channels. The state still flows through registers and datapath wires, and dynamic power depends on how many bits switch. Correlation power analysis on the first or last round works against an AES instruction as it does against a hardware core ([correlation power analysis](/correlation-power-analysis)). Defending against it needs masking or hiding inside the hardware, which a fixed instruction cannot add from software.
> 2. **What the modes promise.** Arm's DIT (data-independent timing, added in Armv8.4) is a bit in PSTATE. While it is set, a listed set of instructions, including integer arithmetic, logic, shifts, multiplications and the crypto instructions, takes a time that does not depend on the values of its operands. Intel's DOITM (data operand independent timing mode) is an opt-in control with the same meaning for a listed set of instructions on processors that support it. RISC-V's Zkt is an extension name: an implementation that claims it guarantees data-independent latency for a listed set of instructions, so constant-time software can rely on them ([DIT and DOIT](/crypto-instructions-and-accelerators#dit-doit)).
> 3. **Cost.** The processor may turn off optimisations that depend on data values, such as early exits in multipliers or prefetchers that act on loaded values, so code runs slightly slower in the mode.
> 4. **Limits.** Each promise covers timing only, and only the listed instructions. Branches and memory addresses that depend on secrets are still the programmer's responsibility, and power and EM leakage are outside all three. An interviewer expects you to say that these are contracts: read the list before relying on it.

### Question 22. Why software never sees the key in an accelerator {#accelerator}

An SoC has an AES accelerator, a key manager and a RISC-V core with Zkr. Explain key sideloading, what it protects against and what it does not, and what the `seed` CSR of Zkr returns.

> [!SOLUTION] Show solution
>
> 1. **Sideloading.** The key manager derives keys from device secrets and writes them over dedicated wires into the key registers of the AES, KMAC or big-number units. Software chooses which key to use and starts the operation but never reads the key. OpenTitan's key manager works this way for its AES, KMAC and OTBN blocks ([accelerators](/crypto-instructions-and-accelerators#accelerators)).
> 2. **What it stops.** Any software compromise that reads memory: a firmware bug, a malicious application, a debugger attached to the core, a dump of caches or DRAM. The key never exists in a place that software can address.
> 3. **What it does not stop.** Power, EM and fault attacks on the accelerator itself, which is why OpenTitan's AES unit is masked inside. Misuse: compromised software can still ask the accelerator to encrypt or decrypt chosen data, so the accelerator becomes an oracle unless the key manager restricts which keys may be used for which purpose. Attacks that drive the key manager into a different state, which is why its state transitions are themselves protected.
> 4. **Zkr.** The `seed` CSR, at address `0x015`, returns a two-bit status field and, when the status is ES16, 16 bits of entropy from the physical source. Other status values mean the source is running its self-test, is waiting, or has failed. The bits are raw entropy for seeding: software must condition them and feed them into a deterministic random bit generator (NIST SP 800-90A, 800-90B and 800-90C). The CSR is accessible from M-mode, which can delegate it to S-mode and U-mode, and it must be read with a read-write CSR instruction, so a plain `csrr` traps ([true random number generators](/true-random-number-generators)).

## Reading RTL and simulating it {#rtl}

The tools questions check that you can read SystemVerilog as a reviewer, predict what a simulator will do with it, and evaluate a countermeasure in simulation.

### Question 23. What `always_comb`, `#5` and a generate loop mean to a reviewer {#always-comb}

Three short ones from an RTL review. (a) What does `always_comb` guarantee that `always @*` does not? (b) A testbench passes only because a grant signal is assigned with a delay `#5`. Does synthesis honour the delay? (c) A protection block instantiates one entry module inside `for (genvar i = 0; i < 16; i++)`, each entry holds two 32-bit comparators, and the block serves an instruction port and a data port with separate copies. How many comparators does the netlist contain?

> [!SOLUTION] Show solution
>
> 1. **(a)** `always_comb` runs once at time zero, so its outputs are consistent from the start even if its inputs never change. Its sensitivity covers everything read inside, including the bodies of functions it calls, and no other process may write its variables. Tools warn when it infers a latch. A block with `always @*` waits for an input to change, so a block whose inputs never change never runs in simulation, and it does not see signals read inside called functions ([SystemVerilog for security](/reading-rtl-for-security#sv-constructs)).
> 2. **(b)** No. Synthesis ignores `#` delays, usually with a warning; the timing of real hardware comes from the cells and wires and is checked by static timing analysis. A check that works only because of a delay in simulation can behave differently in silicon ([simulation and synthesis](/reading-rtl-for-security#sim-vs-synth)). Zero-delay RTL simulation also shows no glitches, while real logic gates glitch; that matters for masked hardware, where a glitch can combine shares, and for clock-glitch fault injection, which exploits real path delays.
> 3. **(c)** The generate loop unrolls at elaboration into 16 separate entry instances, each with 2 comparators, so a port needs $16 \times 2 = 32$ comparators, and the two ports need 64. Area grows with entries times ports, and so does the number of places where a fault can enter.

### Question 24. Predict the simulation output with X {#x-optimism}

The debug-enable flop below has no reset. The verification test checks that debug access is denied right after power-up. Predict both lines that Icarus Verilog prints, say whether the test catches the bug, and say how to make it catch the bug.

```systemverilog id="xopt-sv"
module xopt;
  logic dbg_ok;                  // no reset: X at power-up
  logic allow_if, allow_mux;

  always_comb begin
    if (dbg_ok) allow_if = 1'b1;
    else        allow_if = 1'b0;
  end
  assign allow_mux = dbg_ok ? 1'b1 : 1'b0;

  initial begin
    #1 $display("dbg_ok=%b allow_if=%b allow_mux=%b", dbg_ok, allow_if, allow_mux);
    dbg_ok = 1'b1;
    #1 $display("dbg_ok=%b allow_if=%b allow_mux=%b", dbg_ok, allow_if, allow_mux);
  end
endmodule
```

> [!SOLUTION] Show solution
>
> 1. At the first display `dbg_ok` has never been assigned, so it is X. An `if` whose condition is X takes the else branch, so `allow_if` is 0. The conditional operator with an X select merges its two inputs bit by bit, and 1 and 0 merge to X, so `allow_mux` is X. After `dbg_ok` becomes 1, both outputs are 1:
>
>    ```text id="xopt-out"
>    dbg_ok=x allow_if=0 allow_mux=x
>    dbg_ok=1 allow_if=1 allow_mux=1
>    ```
>
> 2. The test checks `allow_if` and passes; a check of `allow_mux` would have flagged the X. In silicon the flop powers up as 0 or 1, and if it comes up 1, debug access is open until firmware writes the register. Simulation was optimistic about X and hid a security bug of the kind MITRE lists as CWE-1271, an uninitialised value on reset for a register holding security settings. Figure 4 compares the two worlds ([simulation and synthesis semantics](/reading-rtl-for-security#x-optimism)).
> 3. **Fixes.** Reset every flop that holds a security setting. Add an assertion that the signal is known after reset, `assert (!$isunknown(dbg_ok))`. Run the four-state simulation with X-propagation checks, or prove the reset property formally. Lint rules can flag registers without a reset. In Verilator, which has no X, run with random initial values over several seeds (Question 25).

![Left, simulation: dbg_ok is X after power-up; the if/else block treats X as false and drives allow = 0, so the test that expects 0 passes; the conditional operator gives allow = x, which the test would flag. Right, silicon: the same flop powers up as 0 or as 1; with 0, allow is 0; with 1, allow is 1 and debug is open, the bug the simulation hid.](figures/x-optimism.svg)

*Figure 4. X-optimism: the if/else model passes a test that real hardware can fail.*

### Question 25. Verilator or Icarus? {#verilator}

You need to (a) run ten million cycles of a core under a fault-injection campaign, and (b) find out whether any security register comes out of reset as X. Which simulator do you use for each, and why? What does Verilator do with X, and how can you still use it to find reset bugs? What does `--build` add to `--cc --exe`?

> [!SOLUTION] Show solution
>
> 1. **(a) Verilator.** It translates synthesisable SystemVerilog into a C++ model that is evaluated once per clock edge, with two-state values and no event queue, so it runs much faster than an event-driven simulator. A campaign of many runs needs that speed ([the Verilator flow](/verilator-and-iverilog-for-security-labs#verilator-flow)).
> 2. **(b) Icarus Verilog** (or another four-state simulator). It keeps X and Z and models delays, so an uninitialised register shows up directly as X, as in Question 24.
> 3. **Verilator and X.** Verilator replaces every X by a definite value. `--x-assign` chooses the value for X assignments in the code (0, 1, fast or unique), and `--x-initial` chooses it for variables nothing initialises (0, fast, or the default unique). With unique, the run-time argument `+verilator+rand+reset+2` makes those values random from the seed given by `+verilator+seed+<n>`; without it they are zero. Running the same test with `+verilator+rand+reset+2` and several seeds, and comparing the results, exposes state whose value depends on power-up, which is the two-state way to find a missing reset ([two states or four](/verilator-and-iverilog-for-security-labs#two-state)).
> 4. **The flags.** `--cc` generates the C++ model, `--exe` adds your C++ testbench with its `main`, and `--build` also runs the compiler and linker to produce the executable in one step. With `--binary`, a SystemVerilog testbench replaces the C++ one.
> 5. In practice teams use both, Verilator for volume and a four-state simulator or formal tools for reset and X questions.

### Question 26. Saboteurs or mutants? {#saboteurs}

You must evaluate a countermeasure that duplicates the address comparison in a memory-protection unit and raises an alarm when the copies disagree, against single bit flips. Compare saboteurs and mutants as ways of injecting faults in simulation, describe the campaign, and say how you report the result and what the countermeasure costs.

> [!SOLUTION] Show solution
>
> 1. **Saboteur.** Extra logic inserted on a signal, typically a multiplexer or XOR controlled by testbench inputs that choose the target bit and the cycle. One build covers every injection point and cycle, and it models transient faults. Forcing a signal from the simulator, or writing a public signal in a Verilator model, does the same without changing the RTL ([saboteurs](/verilator-and-iverilog-for-security-labs#saboteurs)).
> 2. **Mutant.** A modified copy of a component, for example a comparator with one output stuck at a value or an operator replaced. Each mutant is a separate build, and it models permanent faults or design errors; mutation testing uses the same idea to grade a testbench ([mutants](/verilator-and-iverilog-for-security-labs#mutants)).
> 3. **Campaign.** Record a golden run. Then, for every chosen signal bit and cycle, inject one flip and compare the outputs with the golden run. Classify each run as masked (no visible effect), detected (the alarm fired), or a security failure (an access that should have been denied was allowed, with no alarm). The [locked-counter campaign](/verilator-and-iverilog-for-security-labs#campaign) is a small example.
> 4. **Report.** State the fault model (single bit flips, which signals, which cycles), the number of injections, and the counts and rates of each class, with a confidence interval if the injection points were sampled. The duplication should turn failures into detections. What remains are flips in logic that both copies share, in the alarm path itself, and common-mode faults such as a clock glitch that affects both copies alike, which a single-bit model does not cover ([fault campaign statistics](/fault-campaign-statistics)).
> 5. **Cost.** In silicon, a second comparator and the compare-and-alarm logic, roughly doubling the area of the comparison. In verification, one simulation per injection, the number of signal bits times the number of cycles, which is why campaigns use fast two-state simulators and sampling.

<Quiz id="q7" />

## Area, overhead and honest numbers {#cost}

The last group is about putting numbers on a defence: area in **gate equivalents** (GE), multiples of the area of one NAND gate, FPGA resources, and performance overheads that survive a careful reviewer.

### Question 27. How large is an N-entry range check? {#yosys-scaling}

A range-check block has $N$ entries; each compares a 32-bit address with a lower and an upper bound and allows the access if $\mathit{lo}_i \le \mathit{addr} < \mathit{hi}_i$ for some entry. The bounds are inputs, so the block holds no registers. Synthesised with Yosys's generic flow, it gives the cell counts and CMOS transistor estimates below. (a) Fit the growth and predict $N = 32$. (b) Convert the estimates to GE. (c) Separately, a cell library has a NAND2 of $0.8\ \mu\text{m}^2$, and a synthesised block occupies $1200\ \mu\text{m}^2$. How many GE is it, and what fraction of a 25 kGE core? (d) What must accompany such numbers in a paper?

| N | Cells | Transistors |
|---|---|---|
| 4 | 1243 | 8868 |
| 8 | 2487 | 17728 |
| 16 | 4975 | 35458 |

> [!SOLUTION] Show solution
>
> 1. **Fit.** Each entry adds its own two comparators and one input to the final OR, so the area should grow linearly. The three points lie on one line: going from 4 to 8 entries adds 1244 cells and from 8 to 16 adds 2488, which is 311 cells per entry in both steps, so the line is $311N - 1$, and it predicts $311 \cdot 32 - 1 = 9951$ cells for $N = 32$. Synthesising $N = 32$ as well gives exactly 9951 cells. Figure 5 plots the four runs ([area scaling](/synthesis-cost-and-fpga-flows#scaling)).
> 2. **Converting to GE.** One GE is the area of a two-input NAND, which in static CMOS has 4 transistors, so dividing a transistor count by 4 gives a rough GE estimate: about 2.2 kGE for $N = 4$ and about 8.9 kGE for $N = 16$. Yosys's generic cell count is a different measure: an XOR and an inverter are one cell each, although their areas differ by a factor of several ([from cells to area](/synthesis-cost-and-fpga-flows#cells-to-area)).
> 3. **The library case.** $1200 / 0.8 = 1500$ GE, or 1.5 kGE, which is 6% of a 25 kGE core.
> 4. **What to report.** The flow and the library (or the estimate used, as here), the technology node, the timing constraint (a faster clock makes the same logic larger), and what is included: the bound registers, the configuration interface and the alarm logic are all outside this block, and a real unit with 16 entries also stores 32 bounds in flip-flops. Numbers from different flows and libraries are not comparable until they are converted to GE in the same way.

![A line chart of Yosys cell count against the number of entries N, with points at N = 4, 8, 16 and 32 lying on a straight line; the cell counts are 1243, 2487, 4975 and 9951. A dashed line through the first three points extends to N = 32 and passes through the measured point.](figures/range-scaling.svg)

*Figure 5. Cells of the N-entry range check from Yosys, with the line through N = 4, 8 and 16.*

### Question 28. FPGA LUTs, GE and bitstream security {#fpga}

(a) True or false: a design that uses 2000 LUTs on an FPGA corresponds to about 2000 GE in an ASIC. (b) Why is bitstream encryption a security feature, what must come with it, and what did the Starbleed attack show about Xilinx 7-series devices?

> [!SOLUTION] Show solution
>
> 1. **(a) False.** A 6-input LUT implements any function of its inputs, which may be a single logic gate or the equivalent of dozens. FPGA designs also use flip-flops, carry chains, DSP blocks and block RAM that have no simple GE equivalent, and each vendor's tools pack logic differently. Compare FPGA results only with results on the same family and tool, and ASIC results only within the same library ([FPGA resources](/synthesis-cost-and-fpga-flows#fpga-fabric)).
> 2. **(b) Why encrypt.** The bitstream is the design. Encrypting it protects the intellectual property and any keys or constants built into the logic. Authenticating it stops an attacker from loading a modified design, for example one with a countermeasure removed or a Trojan added. A secure configuration therefore needs authentication as well as encryption, keys in battery-backed RAM or fuses, readback disabled, and authentication completed before any decrypted configuration takes effect ([protecting the bitstream](/synthesis-cost-and-fpga-flows#bitstream-security)).
> 3. **Starbleed.** Ender, Moradi and Paar (USENIX Security 2020) showed that the 7-series and Virtex-6 devices check the bitstream's HMAC only after decrypting and processing the whole bitstream. By modifying an encrypted bitstream, an attacker with access to the configuration interface makes the device write a decrypted word into the WBSTAR configuration register. That register survives the reset that follows the failed check and can be read out, so the device becomes a decryption oracle, one word per attempt. Because the HMAC key is stored inside the encrypted bitstream, the attacker who decrypts it can also forge valid bitstreams. The flaw is in the configuration logic, so a fix needs new silicon ([Starbleed](/synthesis-cost-and-fpga-flows#starbleed)).

### Question 29. Which mean do you report? {#geomean}

A defence slows four benchmarks by factors of 1.02, 1.05, 1.10 and 2.00. (a) Compute the arithmetic mean of the percentage overheads and the geometric mean of the ratios. (b) Normalise the other way, baseline time over defended time, take the arithmetic mean, and show that it tells a different story. (c) What else must the report contain?

> [!SOLUTION] Show solution
>
> 1. **(a)** The percentage overheads are 2, 5, 10 and 100, with an arithmetic mean of 29.25%. The geometric mean of the ratios is
>
>    $$
>    \begin{aligned}
>    &(1.02 \cdot 1.05 \cdot 1.10 \cdot 2.00)^{1/4} \\
>    &\quad = 2.3562^{1/4} \approx 1.239,
>    \end{aligned}
>    $$
>
>    an overhead of 23.9% ([geometric mean of overheads](/measuring-performance-overhead#means)).
> 2. **(b)** The inverse ratios are 0.980, 0.952, 0.909 and 0.500, with an arithmetic mean of 0.835. Read as a slowdown that is $1/0.835 \approx 1.197$, about 19.7%, a third answer from the same measurements. The geometric mean of the inverse ratios is exactly $1/1.239$, so it gives 23.9% either way. Fleming and Wallace (1986) showed that the geometric mean is the only mean of normalised results that does not depend on which system is the reference.
> 3. **(c)** Every per-benchmark number, because the one benchmark that doubles its time is the finding; the baseline configuration; the number of repetitions and the variation between them; the suite and why it fits the defence; and the worst case next to the mean.

### Question 30. Instructions per call, and a report to review {#cfi-overhead}

A control-flow integrity scheme adds 3 instructions to every call and its return. Program A makes one call every 25 instructions and program B one every 250. (a) Estimate the instruction overhead of each. (b) Why can't you turn that into a time overhead with the cycle counter under QEMU? (c) A paper reports "CFI costs 1.2% on average", measured on B and two similar programs against a baseline compiled without optimisation. Name the problems.

> [!SOLUTION] Show solution
>
> 1. **(a)** A executes 3 extra instructions per 25, a 12% increase; B executes 3 per 250, a 1.2% increase ([measuring overhead](/measuring-performance-overhead#label-check)).
> 2. **(b)** Extra instructions do not cost one cycle each. Shadow-stack accesses can miss in the cache, extra branches can mispredict, and some instructions overlap with stalls that were already there. Under QEMU in user mode, `cycle` and `instret` both read a tick counter of the host, so neither measures the guest; in full-system mode with instruction counting, `instret` becomes a repeatable instruction count, but no QEMU counter gives the cycles of a real pipeline ([a measurement protocol](/measuring-performance-overhead#protocol)). Time overheads need real hardware or a cycle-accurate model such as an RTL simulation.
> 3. **(c)** Van der Kouwe and colleagues (EuroS&P 2019) catalogued such errors as [benchmarking crimes](/measuring-performance-overhead#crimes), called flaws in the published version. This report commits several: selective benchmarks (only call-light programs, while the call-heavy A shows ten times the overhead), a baseline that is not the configuration people ship (unoptimised code runs more instructions, which shrinks the relative cost), an average without the per-program numbers, and no measure of variation. A fair report runs a complete suite (Embench for microcontrollers, SPEC CPU for servers) against an optimised baseline and reports the geometric mean with every individual result.

<Quiz id="q8" />

## A whiteboard question {#whiteboard}

The last question has no single answer. The interviewer wants to see the earlier answers used together and the costs stated.

### Question 31. Protect external memory on a RISC-V microcontroller {#memory-design}

A RISC-V microcontroller runs code from external flash and keeps data in external PSRAM. The attacker owns the board: they can read and write both chips and the bus between them, and they can measure the chip's power. Design the cryptographic path: the mode for each memory, integrity and tag size, where keys come from, how AES is implemented, how you verify the RTL, and how you report the cost.

> [!SOLUTION] Show solution
>
> 1. **Flash (code, read-mostly).** Confidentiality with XTS keyed per device, so no metadata is needed, plus integrity: a MAC per line, or verifying the image at boot and running from on-chip SRAM. Rollback to an older signed image is a separate threat, handled by a version check in secure boot (Questions 15 and 17).
> 2. **PSRAM (data, read-write).** AES-CTR with the address and a per-line write counter, so no keystream ever repeats (Question 14), and a MAC per line over the ciphertext, address and counter. A Carter-Wegman MAC fits the datapath (Question 19). A 64-bit tag gives a chance of $2^{-44}$ for $2^{20}$ attempts, and a failure locks the controller (Question 18). Counters stored in PSRAM can be replayed, so they need a tree of MACs with its root on chip; a small PSRAM may keep all counters on chip instead.
> 3. **Keys.** Fresh per-boot keys from the TRNG through Zkr and a DRBG, so counters may restart at every boot (Question 2), and sideloaded into the AES engine so firmware never holds them (Question 22).
> 4. **AES.** A round-based hardware core, which has no cache channel. Power analysis is in the threat model, so the core must be masked; the threshold-implementation figures of Question 7 show what that costs in area. The CTR keystream is computed while the PSRAM read is in flight, which needs the counter early, from a small on-chip counter cache.
> 5. **Verification.** Reset on every security register, with assertions that they are known after reset (Question 24); Verilator campaigns with saboteurs on the counter, the tag comparison and the lock (Questions 25 and 26); four-state simulation for X.
> 6. **Cost.** Area in kGE from synthesis with the library and constraints stated (Question 27); metadata per line (tag and counter bits over 512 data bits); performance as instruction counts and memory latency on a complete embedded suite, summarised by the geometric mean with every benchmark listed (Questions 29 and 30).

## From cryptography to memory isolation {#next}

An interviewer who liked your answer to Question 31 usually asks next who else can reach the PSRAM controller: a DMA engine, a debug port, a second core, or code running in M-mode. Encryption protects data from an attacker outside the chip; the checks that keep software and bus initiators inside the chip apart are the subject of Part V, which starts with [MPU, PMP, MMU and compartmentalisation](/isolation-primitives-mpu-pmp-mmu).
