---
title: "LFSRs, RC4 and Stream-Cipher Security"
slug: "lfsrs-rc4-and-stream-cipher-security"
date: "2026-12-24"
updated: "2026-12-24"
description: "Why the classical stream ciphers fell, from linear feedback shift registers and the Berlekamp-Massey algorithm through A5/1, correlation attacks and the biases of RC4, and what a stream cipher built on a secure pseudorandom function does and does not guarantee."
tags: [cryptography, stream-ciphers, lfsr, berlekamp-massey, linear-complexity, a5-1, correlation-attack, rc4, ind-cpa, nonces, malleability, authenticated-encryption]
series: "cryptography"
series_order: 15
teaches: [crypto-lfsr, crypto-feedback-polynomial, crypto-maximal-length-lfsr, crypto-m-sequence-statistics, crypto-berlekamp-massey, crypto-linear-complexity, crypto-nonlinear-combiner, crypto-a5-1, crypto-correlation-attack, crypto-algebraic-attack, crypto-rc4, crypto-rc4-biases, crypto-fms-attack-on-wep, crypto-estream, crypto-nonce-based-ind-cpa, crypto-nonce-respecting-adversary, crypto-nonce-limits-and-rekeying, crypto-nonce-misuse-resistance, crypto-stream-cipher-malleability, crypto-replay-attack, crypto-encrypt-then-mac]
mentions: [crypto-binary-extension-fields, crypto-primitive-element-and-log-tables, crypto-kerckhoffs-principle, pseudorandom-function, game-hopping, ind-cca, siv-mode, chacha20, poly1305, time-memory-trade-off]
prerequisites: [perfect-secrecy-and-stream-ciphers, pseudorandomness, finite-fields]
merged_from: []
---

The [previous chapter](/perfect-secrecy-and-stream-ciphers) replaced the one-time pad's long random key by the output of a pseudorandom generator. A short key is stretched into a keystream, and the ciphertext is the plaintext XORed with that keystream. Such a cipher is exactly as strong as its generator. For most of the twentieth century generators were designed without proofs and accepted when their output looked random enough. This chapter follows three of those designs, the linear feedback shift register, the A5/1 cipher of GSM phones and RC4, and the attack that broke each of them. It then states precisely what a stream cipher built on a secure pseudorandom function guarantees, and what it leaves to other tools: protection against tampering and against replays.

The Python programs are small models written for learning; real systems should use a vetted cryptographic library.

## Before proofs: how stream ciphers were judged {#timeline}

For decades a keystream generator was judged by statistical tests. Designers checked that zeros and ones appeared equally often, that pairs and runs of bits had the right frequencies and that the period was long. A test of this kind can only show that one particular pattern is absent. Modern designs are judged by a different standard: the designers argue that whole classes of attack (linear, differential, correlation, algebraic) fail, and where possible they give a [reduction](/reduction-proofs) showing that any attack on the cipher yields an attack on a smaller, well-studied primitive.

| Year | Design | Main idea | Today |
|---|---|---|---|
| 1960s | LFSR keystreams | a linear recurrence on bits | broken outright |
| 1987 | RC4 | a shuffled table of the 256 byte values | broken: biased output |
| 1987 | A5/1 | three LFSRs that step irregularly | broken: precomputed tables |
| 2005 | Salsa20 | additions, rotations and XORs (ARX) | no practical attack known |
| 2008 | ChaCha20 | ARX with faster diffusion | no practical attack known |

Shift registers were the workhorse of military encryption from the 1940s to the 1990s because they cost almost nothing in hardware. One still scrambles the data of DVB-S2 satellite television, where it only spreads the signal's energy evenly over the spectrum.

## The linear feedback shift register {#lfsr}

A linear feedback shift register (LFSR) is a row of $n$ one-bit cells. On each tick of its clock three things happen at once: the rightmost cell is sent to the output, every cell moves one place to the right, and the leftmost cell receives the XOR of a fixed set of cells, called the taps, read before the move.

![A row of four boxes labelled s3, s2, s1, s0 from left to right, holding the seed bits 0, 0, 0, 1, so the rightmost cell s0 holds 1. Wires from the two rightmost cells, s1 and s0, run down to an XOR circle, and the XOR output runs back around into the leftmost cell s3. An arrow leaves s0 on the right, labelled output. A line below gives the rule s4 equals s1 XOR s0](figures/lfsr4.svg)

*Figure 1. A 4-bit LFSR with taps at the two rightmost cells. Each tick outputs the rightmost bit, shifts right and feeds the XOR of the taps into the left.*

Name the bits in the order they leave: $s_0, s_1, s_2, \dots$. While the register holds $s_i, \dots, s_{i+n-1}$, with $s_i$ in the rightmost cell, the bit it computes for the leftmost cell is $s_{i+n}$.

> [!DEFINITION] Linear feedback shift register
> An LFSR of length $n$ over GF(2) has a seed $(s_0, \dots, s_{n-1})$ and fixed coefficients $c_0 = 1$ and $c_1, \dots, c_{n-1}$ in $\{0, 1\}$. It outputs $s_0, s_1, s_2, \dots$, one bit per clock tick, where
> $$
> s_{i+n} = c_{n-1}s_{i+n-1} \oplus \cdots \oplus c_1 s_{i+1} \oplus c_0 s_i .
> $$
> Its **feedback polynomial** (also called the connection polynomial) is
> $$
> p(x) = x^n + c_{n-1}x^{n-1} + \cdots + c_1 x + c_0
> $$
> over GF(2).

The condition $c_0 = 1$ keeps the rightmost cell in use; with $c_0 = 0$ the register would behave like a shorter one.

The register of Figure 1 taps cells $s_0$ and $s_1$, so its recurrence is $s_{i+4} = s_{i+1} \oplus s_i$ and its feedback polynomial is $x^4 + x + 1$. Start it from the seed $(s_0, s_1, s_2, s_3) = (1, 0, 0, 0)$. The first new bit is $s_4 = s_1 \oplus s_0 = 0 \oplus 1 = 1$, and the next three are $s_5 = s_2 \oplus s_1 = 0$, $s_6 = s_3 \oplus s_2 = 0$ and $s_7 = s_4 \oplus s_3 = 1 \oplus 0 = 1$. The program clocks it 30 times.

```python title="lfsr.py"
# A 4-bit LFSR with feedback polynomial x^4 + x + 1 (a toy for learning only).
from itertools import groupby


def step(s, taps):                    # s[0] is the rightmost cell, the next output
    fb = 0
    for t in taps:                    # new bit = XOR of the tapped cells
        fb ^= s[t]
    return s[1:] + [fb]               # shift right, feed the new bit in on the left


def period(seed, taps):
    s, p = step(seed, taps), 1
    while s != seed:
        s, p = step(s, taps), p + 1
    return p


s, bits = [1, 0, 0, 0], []
for _ in range(30):
    bits.append(s[0])
    s = step(s, [0, 1])
print("bits 0-14 :", "".join(map(str, bits[:15])))
print("bits 15-29:", "".join(map(str, bits[15:])))
print("ones:", bits[:15].count(1), " zeros:", bits[:15].count(0))
print("runs:", sorted((v, len(list(g))) for v, g in groupby(bits[4:19])))
seeds = [[(x >> b) & 1 for b in range(4)] for x in range(16)]
print("x^4+x+1 periods:", sorted({period(sd, [0, 1]) for sd in seeds[1:]}))
print("zero seed period:", period(seeds[0], [0, 1]))
print("x^4+x^3+x^2+x+1 periods:", sorted({period(sd, [0, 1, 2, 3]) for sd in seeds[1:]}))
```

```text id="lfsr-out"
bits 0-14 : 100010011010111
bits 15-29: 100010011010111
ones: 8  zeros: 7
runs: [(0, 1), (0, 1), (0, 2), (0, 3), (1, 1), (1, 1), (1, 2), (1, 4)]
x^4+x+1 periods: [15]
zero seed period: 1
x^4+x^3+x^2+x+1 periods: [5]
```

The first 15 bits are 100010011010111, and then the same 15 bits come again.

## Period and primitive polynomials {#period}

The register holds $n$ bits, so it has at most $2^n$ states, and each state determines the next. Once a state repeats, the output repeats from there on. The all-zero state is useless, because the XOR of zeros is zero and the register stays at zero forever (the program's "zero seed period: 1"). That leaves $2^n - 1$ states, and a register that passes through all of them before repeating has the largest possible period, $2^n - 1$. Which registers do that depends only on the feedback polynomial.

> [!DEFINITION] Primitive polynomial
> A polynomial $p(x)$ of degree $n$ over GF(2) is **primitive** if it is irreducible and its roots have the maximum order $2^n - 1$ in the multiplicative group of GF($2^n$). An LFSR whose feedback polynomial is primitive has period $2^n - 1$ from every nonzero seed. Its output is called a maximal-length sequence, or **m-sequence**.

The polynomial $x^4 + x + 1$ is primitive, so all 15 nonzero seeds give period $2^4 - 1 = 15$: they are the 15 positions on one cycle. Irreducibility alone is not enough. The polynomial $x^4 + x^3 + x^2 + x + 1$ is irreducible, but it divides $x^5 - 1$, so its roots have order 5. The program shows that every nonzero seed then has period 5: the 15 nonzero states fall into three separate cycles of five.

> [!DEEPER] Going deeper: the register inside GF(16)
> The chapter on [finite fields](/finite-fields#gf16) built GF(16) from the same polynomial, with $\alpha^4 = \alpha + 1$. Multiplying by $\alpha^i$ gives $\alpha^{i+4} = \alpha^{i+1} + \alpha^i$, which is the register's recurrence. Now apply the **trace** $\mathrm{Tr}(y) = y + y^2 + y^4 + y^8$, a map from GF(16) to GF(2) that respects addition. For any fixed $\theta$ in GF(16), the bits $s_i = \mathrm{Tr}(\theta\alpha^i)$ satisfy $s_{i+4} = s_{i+1} \oplus s_i$, so they are an output of the register. With $\theta = 1$ the output is $\mathrm{Tr}(\alpha^i)$, and the 15 nonzero choices of $\theta$ give the 15 nonzero seeds. The sequence repeats when $\alpha^i$ does, so the period of the register is the order of $\alpha$ in GF($2^n$)$^*$. That order is $2^n - 1$ exactly when $\alpha$ is a primitive element, which is where primitive polynomials get their name.

**The statistics of an m-sequence.** During one period the register visits every nonzero $n$-bit state exactly once, and the output bit is the rightmost bit of the state. Counting states gives the balance and run properties that Solomon Golomb listed for these sequences. In one period of a maximal LFSR:

1. ones outnumber zeros by exactly one ($2^{n-1}$ ones, since that many nonzero states end in 1);
2. for each bit value and each run length $k$ with $1 \le k \le n - 2$ there are $2^{n-k-2}$ runs;
3. there is one run of $n - 1$ zeros and one run of $n$ ones.

For $n = 4$ that predicts 8 ones and 7 zeros, $2^{4-1-2} = 2$ runs of length 1 and $2^{4-2-2} = 1$ run of length 2 of each value, one run of 3 zeros and one run of 4 ones. The program's runs line, read around the cycle, shows exactly this. Such sequences suit spread-spectrum radio, navigation codes and scramblers, where good statistics are all that is needed. For secrecy they are useless.

<Quiz id="q1" />

## Berlekamp-Massey: 2n bits reveal the register {#berlekamp-massey}

Every output bit of an LFSR is an XOR of seed bits. That holds for the seed itself, and each new bit is an XOR of earlier ones. The output is therefore a **linear** function of the state, and linearity is what an attacker exploits. Keystream is easy to obtain: ciphertext XOR known plaintext gives it, and file formats and network protocols are full of predictable headers.

If the attacker knows the taps, $n$ consecutive keystream bits are the register's state, and from the state every later bit follows. If the taps are secret as well, $2n$ consecutive bits give $n$ linear equations $s_{i+n} = c_{n-1}s_{i+n-1} \oplus \cdots \oplus c_0 s_i$ for $i = 0, \dots, n - 1$ in the $n$ unknown coefficients, which Gaussian elimination solves. An algorithm from coding theory does even better.

> [!THEOREM] Berlekamp-Massey
> Given bits $s_0, \dots, s_{N-1}$, the Berlekamp-Massey algorithm finds a shortest LFSR that produces them, using $O(N^2)$ operations on bits. If the bits come from an LFSR of length $n$ and $N \ge 2n$, the register it finds produces the whole infinite sequence.

James Massey published the algorithm in 1969 as a shift-register reading of Elwyn Berlekamp's 1968 decoder for BCH codes. It reads the bits one at a time and keeps a candidate **connection polynomial** $C(x) = 1 + c_1x + \cdots + c_Lx^L$, which predicts $s_i = c_1s_{i-1} \oplus \cdots \oplus c_Ls_{i-L}$, together with its length $L$. For each new bit it computes the **discrepancy** $d$, the XOR of the bit and the prediction. If $d = 0$ the candidate stands. If $d = 1$ it adds a shifted copy of the polynomial saved at the last length change, which repairs the prediction for this bit without disturbing the earlier ones, and if $2L \le i$ the length grows to $i + 1 - L$. The invariant is that $L$ is the smallest length that produces the bits read so far. The connection polynomial is the feedback polynomial read backwards, $p(x) = x^L C(1/x)$.

```python title="bm.py (the algorithm)"
def berlekamp_massey(s):
    c, b = [1], [1]          # c: current connection polynomial C(x), b: C(x) before the last length change
    L, m = 0, 1              # L: current LFSR length, m: steps since b was saved
    for i in range(len(s)):
        d = s[i]             # discrepancy: does C predict bit i?
        for j in range(1, L + 1):
            d ^= c[j] & s[i - j]
        if d == 0:
            m += 1
            continue
        t = c[:]
        c = c + [0] * (len(b) + m - len(c))
        for j, bj in enumerate(b):
            c[j + m] ^= bj   # C(x) <- C(x) + x^m B(x) fixes the mismatch
        if 2 * L <= i:
            L, b, m = i + 1 - L, t, 1
        else:
            m += 1
    return c[:L + 1] + [0] * (L + 1 - len(c)), L
```

<details><summary>Full program: Berlekamp-Massey on the 4-bit register, a 256-bit register and random bits</summary>

```python title="bm.py"
# Berlekamp-Massey over GF(2): the shortest LFSR that produces a bit sequence (for learning only).
import random


def berlekamp_massey(s):
    c, b = [1], [1]          # c: current connection polynomial C(x), b: C(x) before the last length change
    L, m = 0, 1              # L: current LFSR length, m: steps since b was saved
    for i in range(len(s)):
        d = s[i]             # discrepancy: does C predict bit i?
        for j in range(1, L + 1):
            d ^= c[j] & s[i - j]
        if d == 0:
            m += 1
            continue
        t = c[:]
        c = c + [0] * (len(b) + m - len(c))
        for j, bj in enumerate(b):
            c[j + m] ^= bj   # C(x) <- C(x) + x^m B(x) fixes the mismatch
        if 2 * L <= i:
            L, b, m = i + 1 - L, t, 1
        else:
            m += 1
    return c[:L + 1] + [0] * (L + 1 - len(c)), L


def predict(s, c, L, count):  # run the found LFSR forward from the last L bits
    s = list(s)
    for _ in range(count):
        bit = 0
        for j in range(1, L + 1):
            bit ^= c[j] & s[-j]
        s.append(bit)
    return s[-count:]


def poly(c, L):              # feedback polynomial p(x) = x^L C(1/x)
    terms = ["x^%d" % (L - j) if L - j > 1 else ("x" if L - j == 1 else "1")
             for j in range(L + 1) if c[j]]
    return " + ".join(terms)


seen = [1, 0, 0, 0, 1, 0, 0, 1]
c, L = berlekamp_massey(seen)
print("length", L, " p(x) =", poly(c, L), " start state", seen[:L])
print("next four bits:", predict(seen, c, L, 4))

rng = random.Random(1968)                       # fixed seed: every run prints the same
n = 256
taps = [1] + [rng.randrange(2) for _ in range(n - 1)]
state = [rng.randrange(2) for _ in range(n)]
stream = state[:]
for i in range(n, 2 * n + 1000):
    bit = 0
    for j in range(n):
        bit ^= taps[j] & stream[i - n + j]
    stream.append(bit)
c, L = berlekamp_massey(stream[:2 * n])
print("256-bit LFSR, from 512 bits: L =", L,
      " next 1000 bits right:", predict(stream[:2 * n], c, L, 1000) == stream[2 * n:])
for N in (100, 1000):
    r = [rng.randrange(2) for _ in range(N)]
    print("random", N, "bits: linear complexity", berlekamp_massey(r)[1])
```

</details>

```text id="bm-out"
length 4  p(x) = x^4 + x + 1  start state [1, 0, 0, 0]
next four bits: [1, 0, 1, 0]
256-bit LFSR, from 512 bits: L = 256  next 1000 bits right: True
random 100 bits: linear complexity 50
random 1000 bits: linear complexity 500
```

From the first $2 \times 4 = 8$ bits, 10001001, the algorithm recovers length 4, the polynomial $x^4 + x + 1$ and the starting state $(1, 0, 0, 0)$, and it predicts the next four bits 1, 0, 1, 0, which are bits 8 to 11 of the earlier run. A register of length 256 with random taps falls to 512 known bits, and the recovered register predicts the next 1000 bits correctly. An LFSR of length $n$ can never offer more than $n$ bits of security, and in practice it offers none, since the attack costs only $2n$ known bits and $O(n^2)$ work.

<Quiz id="q2" />

## Linear complexity as a distinguisher {#linear-complexity}

The algorithm measures a property that every bit sequence has.

> [!DEFINITION] Linear complexity
> The **linear complexity** of a bit sequence, finite or periodic, is the smallest length of an LFSR that can generate it.

A truly random sequence of $N$ bits has linear complexity close to $N/2$, as the last two lines of the program show (50 for 100 bits, 500 for 1000). The keystream of a length-$n$ LFSR has linear complexity exactly $n$, however long the sequence is. Berlekamp-Massey therefore gives a [distinguisher](/pseudorandomness) that runs in polynomial time: read a few times $2n$ bits, compute the linear complexity, and answer "LFSR" when it is far below half the length. Its advantage is close to 1. High linear complexity is necessary for a keystream and nowhere near sufficient: $N - 1$ zeros followed by a single one has linear complexity $N$, the largest possible, and no one would encrypt with it.

<Quiz id="q3" />

## Nonlinear combiners and A5/1 {#combiners}

Designers kept the LFSR, which is cheap and has a guaranteed long period, and tried to destroy its linearity. There are two classic ways. A **nonlinear combiner** runs several LFSRs side by side and outputs $f(x_1, \dots, x_k)$ of their output bits, where $f$ is a nonlinear Boolean function. **Irregular clocking** lets some of the bits decide which registers step on each tick.

A5/1, the voice cipher of GSM mobile phones (now deprecated), uses irregular clocking. Its three LFSRs have lengths 19, 22 and 23, so the state holds $19 + 22 + 23 = 64$ bits, filled from the session key and the frame number. Each register has one clock bit near its middle. On every tick the majority of the three clock bits is computed, and only the registers whose clock bit agrees with the majority step. At least two registers move on each tick, and each one moves with probability 3/4. The output bit is the XOR of the three registers' output bits.

![Three horizontal registers stacked one above another, labelled R1 with 19 bits, R2 with 22 bits and R3 with 23 bits. One shaded cell near the middle of each register is marked clock bit. A box below states that the majority of the clock bits decides, and the registers that agree with it step. On the right, the output cell of each register feeds one XOR circle whose output is the keystream bit](figures/a51.svg)

*Figure 2. A5/1: three registers stepped by a majority vote on their clock bits; the keystream bit is the XOR of their outputs.*

Because the clocking depends on the state, the output is no longer a linear function of the key, and Berlekamp-Massey does not apply directly. A5/1 fell anyway. The algorithm was kept secret: designed in 1987 and in phones from about 1991, it was reverse-engineered and published in 1999. A 64-bit state is small enough for a precomputation that maps keystream to state once and then answers lookups quickly. In 2003 Barkan, Biham and Keller described an active attack on GSM that needs about $2^{20}$ steps, and in 2010 public rainbow tables made real-time decryption of GSM calls practical. Three weak registers combined in an ad hoc way gave a weak cipher.

## Correlation and algebraic attacks {#correlation}

A combiner fails in a second, quieter way. Suppose that

$$
\Pr\bigl[f(x_1, x_2, x_3) = x_1\bigr] > \tfrac{1}{2}.
$$

Then the keystream agrees with the output of register 1 more often than chance. The attacker tries every seed of register 1 alone, counts how often its output agrees with the keystream, and keeps the seed that agrees most often. The other registers follow in the same way, or by plain search once one is known. This **correlation attack** (Siegenthaler, 1985) is divide and conquer, and it brings the cost of exhaustive search down from

$$
2^{n_1 + n_2 + n_3} \quad\text{to}\quad 2^{n_1} + 2^{n_2} + 2^{n_3}.
$$

The Geffe generator shows it clearly. It outputs $x_1$ when $x_2 = 1$ and $x_3$ when $x_2 = 0$, that is $f = x_1x_2 \oplus (1 \oplus x_2)x_3$. The output equals $x_1$ whenever $x_2 = 1$, which happens half the time, and also when $x_2 = 0$ and $x_3$ happens to equal $x_1$, a further quarter, so $\Pr[f = x_1] = 3/4$, and by symmetry $\Pr[f = x_3] = 3/4$. With registers of lengths 5, 6 and 7 the search space shrinks from $2^{18} = 262{,}144$ seed triples to at most $2^5 + 2^6 + 2^7 = 224$ seeds.

<details><summary>Full program: a correlation attack on a toy Geffe generator</summary>

```python title="geffe.py"
# A correlation attack on the Geffe generator, a toy combiner of three small LFSRs (for learning only).
def lfsr(seed, taps, n, count):            # seed: integer, bit 0 = next output
    s, out = [(seed >> b) & 1 for b in range(n)], []
    for _ in range(count):
        out.append(s[0])
        fb = 0
        for t in taps:
            fb ^= s[t]
        s = s[1:] + [fb]
    return out


REGS = [(5, [0, 2]), (6, [0, 1]), (7, [0, 1])]   # x^5+x^2+1, x^6+x+1, x^7+x+1 (all primitive)
SECRET = [0b10110, 0b100111, 0b1011001]         # the key: one nonzero seed per register
N = 200                                         # keystream bits the attacker sees


def geffe(seeds):
    x1, x2, x3 = (lfsr(sd, t, n, N) for sd, (n, t) in zip(seeds, REGS))
    return [a if b else c for a, b, c in zip(x1, x2, x3)]   # f = x1 x2 + (1 + x2) x3


z = geffe(SECRET)
print("agreement of z with x1, x2, x3:",
      [sum(a == b for a, b in zip(z, lfsr(sd, t, n, N))) / N for sd, (n, t) in zip(SECRET, REGS)])
guess, tried = [None] * 3, 0
for r in (0, 2):                                # registers 1 and 3 leak: try each alone
    n, t = REGS[r]
    score = {sd: sum(a == b for a, b in zip(z, lfsr(sd, t, n, N))) for sd in range(1, 2 ** n)}
    tried += 2 ** n - 1
    best, second = sorted(score, key=score.get, reverse=True)[:2]
    guess[r] = best
    print("register", r + 1, "best seed", bin(best), "agrees on", score[best], "of", N,
          " runner-up", score[second])
n, t = REGS[1]                                  # register 2 is uncorrelated: search it with the others fixed
guess[1] = next(sd for sd in range(1, 2 ** n) if geffe([guess[0], sd, guess[2]]) == z)
tried += guess[1]
print("recovered key == secret:", guess == SECRET)
print("seeds tried:", tried, " versus all combinations:", (2 ** 5 - 1) * (2 ** 6 - 1) * (2 ** 7 - 1))
```

```text id="geffe-out"
agreement of z with x1, x2, x3: [0.755, 0.51, 0.745]
register 1 best seed 0b10110 agrees on 151 of 200  runner-up 109
register 3 best seed 0b1011001 agrees on 149 of 200  runner-up 116
recovered key == secret: True
seeds tried: 197  versus all combinations: 248031
```

</details>

From 200 keystream bits, the right seed of register 1 agrees on 151 positions while the best wrong seed reaches only 109, so the attack has no doubt. Register 2 is then found by search with the other two fixed, and the whole key comes out after 197 trial seeds, where brute force would face 248,031 combinations of nonzero seeds.

**Algebraic attacks** take another route. Since the LFSR outputs are linear in the seed bits, each keystream bit is a polynomial over GF(2) in the unknown seed bits, of degree at most the degree of $f$. Enough keystream gives a system of such equations. When the degree is low, the attacker can linearise it by treating every product of variables as a new unknown and solving the resulting linear system, or can solve it with Gröbner bases. For the Geffe generator, of degree 2, with its 18 unknown seed bits, there are at most $18 + \binom{18}{2} = 171$ monomials, so about 171 keystream bits and one Gaussian elimination recover the key. Courtois and Meier showed in 2003 that this approach reaches far larger registers whenever the combining function has low algebraic degree.

<Quiz id="q4" />

## RC4 {#rc4}

No stream cipher has been deployed more widely than RC4. Ron Rivest designed it in 1987 for RSA Data Security, which kept it as a trade secret. In September 1994 someone posted the algorithm anonymously to the Cypherpunks mailing list, people with licensed copies confirmed that its output matched, and public analysis began. It protected SSL and TLS from about 1995 until 2015, as well as the Wi-Fi standards WEP and WPA-TKIP and older Microsoft Office files. Its appeal was simplicity: it fits in a few lines, and each output byte costs three table lookups and one swap, with no multiplication.

The state is a permutation $S$ of the 256 byte values and two indices $i$ and $j$. The key-scheduling algorithm (KSA) mixes a key $K$ of $\ell$ bytes, with $1 \le \ell \le 256$, into $S$:

$$
\begin{aligned}
&S[i] = i \text{ for all } i,\quad j = 0;\\
&\text{for } i = 0, \dots, 255:\\
&\quad j = (j + S[i] + K[i \bmod \ell]) \bmod 256,\\
&\quad \text{swap } S[i], S[j].
\end{aligned}
$$

The pseudo-random generation algorithm (PRGA) then starts from $i = j = 0$ and repeats, once per output byte,

$$
\begin{aligned}
i &= (i + 1) \bmod 256,\\
j &= (j + S[i]) \bmod 256,\\
&\text{swap } S[i], S[j],\\
z &= S[(S[i] + S[j]) \bmod 256].
\end{aligned}
$$

The program follows this description, checks the first 16 keystream bytes for the key `0102030405` against the test vectors of RFC 6229, and then generates the first two bytes for $256^2 = 65{,}536$ random 16-byte keys and counts how often each is zero.

```python title="rc4.py"
# RC4 written from its description, checked against RFC 6229 (a toy for learning only).
import random


def rc4(key, n):
    S, j = list(range(256)), 0
    for i in range(256):                          # key-scheduling algorithm (KSA)
        j = (j + S[i] + key[i % len(key)]) % 256
        S[i], S[j] = S[j], S[i]
    i = j = 0
    out = bytearray()
    for _ in range(n):                            # pseudo-random generation (PRGA)
        i = (i + 1) % 256
        j = (j + S[i]) % 256
        S[i], S[j] = S[j], S[i]
        out.append(S[(S[i] + S[j]) % 256])
    return bytes(out)


z = rc4(bytes([1, 2, 3, 4, 5]), 16)
print("key 0102030405:", z.hex(" "))
print("equals RFC 6229:", z == bytes.fromhex("b2396305f03dc027ccc3524a0a1118a8"))
rng = random.Random(1994)                         # fixed seed: every run prints the same
keys = [rng.randbytes(16) for _ in range(256 * 256)]
firsts = [rc4(k, 2) for k in keys]
print("keys:", len(keys), " expected zeros per byte if uniform:", len(keys) // 256)
print("z1 == 0:", sum(z[0] == 0 for z in firsts), "  z2 == 0:", sum(z[1] == 0 for z in firsts))
```

```text id="rc4-out"
key 0102030405: b2 39 63 05 f0 3d c0 27 cc c3 52 4a 0a 11 18 a8
equals RFC 6229: True
keys: 65536  expected zeros per byte if uniform: 256
z1 == 0: 264   z2 == 0: 516
```

The first byte was zero 264 times, close to the 256 a uniform byte would give. The second byte was zero 516 times, about twice as often.

## What went wrong with RC4 {#rc4-attacks}

**The second-byte bias.** Mantin and Shamir proved in 2001 that the second output byte is zero with probability about $2/256 = 1/128$, twice the uniform $1/256$. With $256^2 = 65{,}536$ samples a uniform byte gives about 256 zeros with a standard deviation of about 16, so a count near 512 stands out by 16 standard deviations, and the test is right with confidence far above 99%. The bias also recovers plaintext. If the same message is broadcast under many different keys, the second ciphertext byte is $c_2 = m_2 \oplus z_2$, and since $z_2 = 0$ twice as often as any other value, the most frequent $c_2$ is $m_2$ itself. Other early bytes carry smaller biases.

**Fluhrer, Mantin and Shamir (2001).** WEP built each packet's RC4 key by prepending a public 24-bit IV to the secret key. For certain IVs the first keystream byte depends strongly on one byte of the secret key. The first plaintext byte of a WEP packet is a fixed header byte, so every such packet gives a vote for a key byte, and enough votes reveal the key one byte at a time. Attack tools broke WEP networks in minutes. The 24-bit IV was a second flaw: there are only $2^{24}$ IVs, and random IVs repeat after about $2^{12}$ packets, each repeat reusing a keystream.

**Long-term biases.** AlFardan, Bernstein, Paterson, Poettering and Schuldt showed in 2013 that biases persist far into the keystream, beyond the first several hundred bytes. A browser that sends the same cookie in many TLS connections encrypts the same plaintext again and again, and from $2^{30}$ to $2^{32}$ such encryptions the cookie can be recovered.

**Related keys.** Keys that differ in a known way, such as WEP's IV followed by a fixed secret, give correlated keystreams. RC4 has no nonce input, so every protocol had to invent a way to vary the key, and most of these ways were risky.

A common patch, often called RC4-drop, throws away the first few hundred bytes of keystream. It removes the early biases and leaves the long-term ones in place. RFC 7465 prohibited RC4 in TLS in 2015, and the cipher is now considered broken for every purpose.

<Quiz id="q5" />

## Lessons from the classical designs {#lessons}

1. **Linearity is fatal.** Any linear structure that reaches the output gives Berlekamp-Massey or a linear system something to solve.
2. **Small biases add up.** A bias of one part in 256 looks harmless in one message, but protocols repeat cookies and headers millions of times, and repetition turns a bias into plaintext recovery.
3. **Secrecy of the design is no protection.** RC4 and A5/1 were both secret and both leaked. Public, rigorous analysis, as [Kerckhoffs' principle](/what-cryptography-does#kerckhoffs) asks, is what finds weaknesses before attackers do.
4. **The nonce is part of the cipher.** WEP's 24-bit IV was too short and was glued onto the key. Modern ciphers take a nonce of 96 or 192 bits as a separate input.
5. **A patch leaves the cause in place.** Dropping RC4's first bytes treated one symptom of the design.

| Cipher (year) | Nonlinear part | Output bias | Key | Nonce | Jump ahead, run in parallel |
|---|---|---|---|---|---|
| LFSR (1960s) | none | fully predictable | the $n$-bit state | none | no |
| RC4 (1987) | weak | measurable | 40 to 256 bits | none (IV glued to key) | no |
| ChaCha20 (2008) | strong, from ARX | none known | 256 bits | 96 bits | yes |

The European eSTREAM project (2004 to 2008) ran an open competition for new stream ciphers. More than 30 candidates were submitted and several were broken during the contest. The final portfolio held four ciphers for software, Salsa20 among them, and three for hardware, including Trivium and Grain. Trivium and Grain are built from shift registers too, but with nonlinear feedback designed from the start to resist the attacks above.

## IND-CPA for a nonce-based stream cipher {#ind-cpa}

A modern stream cipher takes a key $k$, a public nonce $\nu$ that must never repeat under one key, and a message $m$. A pseudorandom function $F$ turns the key and nonce into a keystream, typically by applying it to the nonce together with a block counter, and

$$
\mathrm{Enc}(k, \nu, m) = m \oplus F_k(\nu),
$$

with the keystream cut to the length of $m$. Security for many messages is stated with the chosen-plaintext game of the chapter on [indistinguishability](/indistinguishability-and-unforgeability), adapted to nonces.

> [!DEFINITION] IND-CPA for a nonce-based cipher
> The challenger picks a random key $k$ and a secret bit $b$. The adversary sends queries $(\nu_i, m_{i,0}, m_{i,1})$ with equal-length messages and receives $c_i = m_{i,b} \oplus F_k(\nu_i)$. A query with $m_{i,0} = m_{i,1}$ is an ordinary encryption request, and the challenge is a query with a fresh nonce $\nu^*$ and two different messages. At the end the adversary outputs a guess $b'$ and wins if $b' = b$. Its advantage is $\bigl|\Pr[b' = b] - \tfrac{1}{2}\bigr|$. A **nonce-respecting** adversary never uses the same nonce in two queries.

![Two vertical lanes, the challenger on the left and the adversary on the right. At the top the challenger draws a key k and a bit b. Arrows from the adversary carry queries nu i, m i 0, m i 1 with distinct nonces; arrows back carry c i equal to m i b XOR F k of nu i. A highlighted pair of arrows shows the challenge with a fresh nonce nu star. At the bottom the adversary sends its guess b prime.](figures/ind-cpa.svg)

*Figure 3. Chosen-plaintext indistinguishability with nonces: each query brings a nonce that has not been used before.*

> [!THEOREM] IND-CPA from a PRF
> Let $F$ be a secure PRF, and let the adversary respect nonces. Then it has only a small advantage in the IND-CPA game against the stream cipher built from $F$. Precisely, for an adversary $A$ making $q$ queries of at most $\ell$ blocks each, there is a PRF adversary $B$ running in time $\mathrm{Time}(A) + O(q\ell)$ with
> $$
> \mathrm{Adv}^{\text{IND-CPA}}(A) \le \mathrm{Adv}^{\text{PRF}}_F(B) + \frac{q^2}{2^{r+1}},
> $$
> where $r$ is the nonce length. The second term covers encryptors that choose random nonces; it is zero for counters.

> [!PROOF]
> The proof compares two games. In **Game 0** the adversary plays the real IND-CPA game. **Game 1** differs in one place: a truly random function $f$ takes the place of $F_k$. In Game 1 the nonces are distinct, so the keystreams $f(\nu_i)$ are independent and uniformly random, and every ciphertext is a one-time-pad encryption. The ciphertexts are then independent of $b$, and the adversary wins with probability exactly $1/2$.
>
> To bound the gap between the games, build $B$. It is given an oracle $O$ that is either $F_k$ or $f$. $B$ picks $b$ itself, runs $A$, answers each query with $m_{i,b} \oplus O(\nu_i)$, and outputs 1 if $A$ guesses $b$. When $O = F_k$, $A$ is playing Game 0; when $O = f$, Game 1. So the difference of $A$'s winning probabilities in the two games is exactly $B$'s PRF advantage, and $B$ spends only $O(q\ell)$ extra work on XORs. If the encryptor draws random $r$-bit nonces, two of them may collide and the one-time-pad step fails; each of the $q(q-1)/2$ pairs collides with probability $2^{-r}$, which adds at most $q^2/2^{r+1}$.

**A concrete number.** Suppose the best PRF advantage against adversaries running for time $2^{128}$ is $\varepsilon = 2^{-128}$, and one key encrypts $q = 2^{32}$ messages under random 96-bit nonces. The bound is

$$
\begin{aligned}
&2^{-128} + \frac{(2^{32})^2}{2^{97}}\\
&= 2^{-128} + 2^{-33} \approx 2^{-33}.
\end{aligned}
$$

The nonce-collision term dominates the PRF term completely. With counter nonces the same key gives $2^{-128}$.

<Quiz id="q6" />

## Nonces: counters, random values and misuse {#nonces}

The nonce-respecting condition limits how the scheme is used, and places no limit on the attacker's computing power. If a nonce repeats, the theorem says nothing, and in fact two ciphertexts under one nonce give $c_1 \oplus c_2 = m_1 \oplus m_2$, the two-time pad of the previous chapter. Many real failures broke this precondition rather than the cipher: WEP's repeated IVs, predictable IVs in TLS 1.0 and counters that overflowed.

A **counter** nonce is unique until it wraps around, so the collision term vanishes; with a 32-bit counter one key can encrypt $2^{32}$ messages. A **random** $r$-bit nonce needs no state, but by the birthday bound collisions become likely near $q \approx 2^{r/2}$ messages, which for 96 bits is $2^{48}$, about 281 trillion. The table sets the safe limit where the collision probability $q^2/2^{r+1}$ stays below $2^{-32}$.

| Nonce | Collision expected near | Safe messages per key |
|---|---|---|
| 32-bit counter | $2^{32}$ (wrap) | $2^{32}$ |
| 64-bit counter | $2^{64}$ (wrap) | $2^{64}$ |
| random, 64 bits | $2^{32}$ | about $2^{16}$ |
| random, 96 bits | $2^{48}$ | about $2^{32}$ |
| random, 192 bits | $2^{96}$ | about $2^{80}$ |

The practical rule is **key rotation**: switch to a fresh key well before either limit. For AES-GCM, TLS 1.3 advises a key update after about $2^{24.5}$ records, and always before a counter could wrap.

Some schemes are designed to survive a repeated nonce. In **SIV** (synthetic IV) encryption, a PRF computes the IV from the message and the associated data (header fields sent in the clear that the tag must also cover), and that IV serves as the nonce of an ordinary stream encryption. The same message with the same associated data always gives the same ciphertext, so a repeated nonce reveals only that an identical pair was sent twice, which is the least a deterministic scheme can leak. The price is a second pass over the message. A bare stream cipher under a repeated nonce leaks the XOR of the two plaintexts.

## Malleability: IND-CPA does not stop tampering {#malleability}

IND-CPA promises that an eavesdropper learns nothing. It promises nothing about an attacker who changes the ciphertext on its way.

> [!THEOREM] Stream ciphers are malleable
> Let $c = m \oplus G(k)$ for any keystream $G(k)$. For every string $\delta$ of the same length, $c \oplus \delta$ decrypts to $m \oplus \delta$, since
> $$
> (c \oplus \delta) \oplus G(k) = m \oplus \delta .
> $$

The attacker needs neither the key nor the full plaintext. Knowing where a field sits and what it holds is enough to set it to any value of the same length.

![Three rows. The top row shows the honest sender: m XOR G of k gives c. The middle row shows the attacker in the network: c XOR delta gives c prime, and the key is absent from this row. The bottom row shows the receiver: c prime XOR G of k gives m XOR delta. Arrows carry c from the first row to the second and c prime from the second to the third.](figures/malleability.svg)

*Figure 4. Malleability. A change δ made to the ciphertext reaches the plaintext unchanged.*

A bank message reads `Pay Alice $100`. The digit 1 is the byte 0x31 and 9 is 0x39, so XORing the ciphertext with $\delta$ = 08 00 00 at the position of the amount turns it into `Pay Alice $900`. In the same way, a login string `role=user &id=12345`, with the role padded to five characters, becomes `role=admin&id=12345` when the attacker XORs in the difference between `"user "` and `"admin"`. Variants of this attack worked against early versions of SSH, which encrypted data without checking its integrity.

```python title="flip.py"
# Changing a stream-cipher plaintext without the key (a toy for learning only).
import hashlib


def keystream(key, nonce, n):                 # SHAKE256 stands in for a good PRG
    return hashlib.shake_256(key + nonce).digest(n)


def xor(a, b):
    return bytes(x ^ y for x, y in zip(a, b))


key = bytes(range(32))                        # fixed key, a different nonce per message
for i, (m, old, new) in enumerate([(b"Pay Alice $100", b"100", b"900"),
                                   (b"role=user &id=12345", b"user ", b"admin")]):
    nonce = i.to_bytes(12, "big")
    c = xor(m, keystream(key, nonce, len(m)))           # the sender encrypts
    at = m.index(old)                                   # the attacker knows the format
    delta = bytes(at) + xor(old, new) + bytes(len(m) - at - len(old))
    c2 = xor(c, delta)                                  # ...and changes only ciphertext
    print("delta:", delta.hex(" "))
    print("receiver decrypts:", xor(c2, keystream(key, nonce, len(c2))))
```

```text id="flip-out"
delta: 00 00 00 00 00 00 00 00 00 00 00 08 00 00
receiver decrypts: b'Pay Alice $900'
delta: 00 00 00 00 00 14 17 08 1b 4e 00 00 00 00 00 00 00 00 00
receiver decrypts: b'role=admin&id=12345'
```

**IND-CPA does not imply IND-CCA.** In the chosen-ciphertext game the adversary may also ask for the decryption of any ciphertext except the challenge. Against a stream cipher it takes the challenge $c^*$, flips its first bit, and asks for the decryption of $c^* \oplus 10\cdots0$. The answer is $m_b \oplus 10\cdots0$; flipping the bit back reveals $m_b$ and hence $b$, so the adversary wins every time. The only fix is a check that rejects modified ciphertexts, which is the job of a message authentication code.

<Quiz id="q7" />

## Replays and authenticated encryption {#aead}

A MAC still leaves one attack open. In a **replay**, the attacker records a valid nonce, ciphertext and tag and sends them again later. The tag verifies and the plaintext decrypts correctly, so `Pay Alice $100` is paid twice. Neither encryption nor authentication can notice this, because the replayed message is genuine. The protocol has to: it numbers its messages or timestamps them, and the receiver refuses anything it has seen. TLS, for example, folds a record sequence number into every nonce.

**Authenticated encryption** combines a cipher with a MAC, and the order matters.

- **Encrypt-then-MAC** encrypts first and computes the tag over the ciphertext and the associated data. The receiver verifies the tag before decrypting anything, so a forged ciphertext is rejected before it can cause a decryption error or a timing difference. Such signals are the basis of the padding-oracle family of attacks. This is the preferred order.
- **Encrypt-and-MAC** computes the tag over the plaintext and encrypts separately. The receiver must decrypt before it can check, and a deterministic tag on the plaintext reveals when two messages are equal.

ChaCha20-Poly1305, specified in RFC 8439, is encrypt-then-MAC. Poly1305 is a one-time MAC: it evaluates a polynomial built from the message blocks modulo the prime $2^{130} - 5$, and each of its keys may authenticate only one message. The construction takes that key from block 0 of the ChaCha20 keystream for the message's nonce and encrypts the message with the blocks after it, so every unique nonce brings a fresh Poly1305 key. The [hardware view of Carter-Wegman MACs](/hashes-macs-and-lightweight-aead#carter-wegman) shows what such a MAC costs in silicon.

| Property | Bare stream cipher | Why |
|---|---|---|
| IND-EAV (one message) | yes | any secure PRG |
| IND-CPA | yes | unique nonces, nonce-respecting use |
| IND-CCA | no | malleable |
| Integrity and authentication | no | add a MAC |
| Nonce-misuse resistance | no | a repeat leaks $m_1 \oplus m_2$ |
| Forward secrecy | no | needs key agreement |

A stream cipher should therefore be used only inside an AEAD (authenticated encryption with associated data) scheme. WEP, early SSH and many proprietary protocols are the cautionary examples.

<Quiz id="q8" />

The next chapter opens [ChaCha20](/chacha20) itself: how twenty rounds of additions, rotations and XORs turn a 256-bit key, a 96-bit nonce and a block counter into keystream, and why its design leaves the attacks of this chapter nothing to hold on to.

## Sources {#sources}

- Golomb, *Shift Register Sequences*, 1967; Berlekamp, *Algebraic Coding Theory*, 1968.
- Massey, "Shift-Register Synthesis and BCH Decoding", *IEEE Trans. Information Theory*, 1969.
- Siegenthaler, "Decrypting a Class of Stream Ciphers Using Ciphertext Only", *IEEE Trans. Computers*, 1985.
- Barkan, Biham and Keller, "Instant Ciphertext-Only Cryptanalysis of GSM Encrypted Communication", CRYPTO 2003.
- Courtois and Meier, "Algebraic Attacks on Stream Ciphers with Linear Feedback", EUROCRYPT 2003.
- Fluhrer, Mantin and Shamir, "Weaknesses in the Key Scheduling Algorithm of RC4", SAC 2001.
- Mantin and Shamir, "A Practical Attack on Broadcast RC4", FSE 2001.
- AlFardan, Bernstein, Paterson, Poettering and Schuldt, "On the Security of RC4 in TLS", USENIX Security 2013.
- Bellare, Desai, Jokipii and Rogaway, "A Concrete Security Treatment of Symmetric Encryption", FOCS 1997.
- Rogaway and Shrimpton, "Deterministic Authenticated-Encryption", EUROCRYPT 2006.
- RFC 6229 (RC4 test vectors), RFC 7465 (RC4 prohibited in TLS), RFC 8439 (ChaCha20-Poly1305), RFC 8446 (TLS 1.3).
