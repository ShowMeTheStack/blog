---
title: "Public-Key Operations as Hardware Sees Them: Modular Exponentiation, CRT, Montgomery and Scalar Multiplication"
slug: "public-key-operations-in-hardware"
date: "2026-12-23"
updated: "2026-12-23"
description: "RSA and elliptic-curve operations are long chains of modular multiplications whose order can follow the secret key. This chapter computes square-and-multiply, CRT decryption, Montgomery multiplication, windowed exponentiation, double-and-add, the Montgomery ladder and ECDSA on small numbers, and marks where each one leaks."
tags: [hardware-security, cryptography, rsa, ecc, ecdsa, modular-exponentiation, montgomery-multiplication, montgomery-ladder, side-channels]
series: "hardware-security"
series_order: 19
teaches: [hws-square-and-multiply, hws-rsa-crt, hws-montgomery-multiplication, hws-sliding-window-exponentiation, hws-ecc-double-and-add, hws-montgomery-ladder, hws-ecdsa-nonce-sensitivity]
mentions: [public-key, digital-signatures]
prerequisites: [crypto-essentials-for-hardware-security]
merged_from: []
---

A chip that checks the signature on a boot image, proves its identity to a server or agrees on a session key runs one of two computations. RSA raises a number to a large power modulo another number. Elliptic-curve cryptography adds a point on a curve to itself many times. Both are long chains of one basic step, a modular multiplication, repeated a few thousand times, and unless the designer prevents it, the order of those steps follows the bits of the secret key.

This chapter computes each operation on numbers small enough to check by hand, writes down the sequence of steps the hardware performs, and marks where the sequence, or a single step, depends on the secret. Timing, cache, power and fault attacks in later parts of the course all start from these sequences. The toy parameters are insecure and only make every step visible; the real sizes are given beside them.

**Prerequisites:** [Cryptography essentials for hardware security](/crypto-essentials-for-hardware-security) for security strength in bits, and [Public-key encryption](/cryptography-for-operating-systems#public-key) for RSA key generation worked by hand.

## RSA on numbers you can check {#rsa-toy}

RSA [key generation](/cryptography-for-operating-systems#rsa-keys) picks two primes $p$ and $q$, publishes the modulus $N = pq$ and an exponent $e$, and keeps the private exponent $d$, chosen so that $ed \equiv 1 \pmod{\varphi(N)}$ with $\varphi(N) = (p-1)(q-1)$. This chapter, and later the chapter on fault attacks, uses the textbook example

$$
\begin{aligned}
p &= 61,\quad q = 53,\quad N = 3233,\\
\varphi &= 60 \cdot 52 = 3120,\quad e = 17,\quad d = 2753,
\end{aligned}
$$

which works because $17 \cdot 2753 = 46801 = 15 \cdot 3120 + 1$. Encrypting $m = 65$ gives $c = 65^{17} \bmod 3233 = 2790$, and decrypting computes $2790^{2753} \bmod 3233$, which returns 65.

A real key has a 2048-bit or 3072-bit modulus, which NIST's key-management recommendation rates at [112 and 128 bits of security](/crypto-essentials-for-hardware-security#strength). The public exponent is almost always $e = 65537 = 2^{16} + 1$, the smallest value the current signature standard, FIPS 186-5, allows. The public operation is therefore cheap. The private exponent is as long as $N$, so the private operation is expensive, and it is the one that handles the secret. That operation is what this chapter follows.

## Square-and-multiply {#square-and-multiply}

A 2048-bit exponent cannot be applied by multiplying $c$ by itself $d$ times. Square-and-multiply needs one or two multiplications per bit of $d$ instead. Read $d$ in binary from the most significant bit. Keep a result $r$, starting at 1. For each bit, square $r$, which doubles the exponent $r$ holds; if the bit is 1, also multiply $r$ by $m$, which adds one to it. After the last bit, $r = m^d$. Every product is reduced modulo $N$ at once, so no number grows beyond twice the size of $N$.

Take $d = 11$, which is $1011$ in binary. The exponent held in $r$ goes through these values:

| Bit | Operations | Exponent of $m$ in $r$ |
|---|---|---|
| 1 | S, M | $0 \to 0 \to 1$ |
| 0 | S | $1 \to 2$ |
| 1 | S, M | $2 \to 4 \to 5$ |
| 1 | S, M | $5 \to 10 \to 11$ |

The sequence of squarings (S) and multiplications (M) is S M S S M S M. The first S and M only square 1 and multiply it by $m$, so real code starts with $r = m$, uses up the leading 1 bit and performs S S M S M.

![Top: seven boxes S, M, S, S, M, S, M grouped under the bits 1, 0, 1, 1, with the exponent held in r after each operation: 0, 1, 2, 4, 5, 10, 11. Middle: starting from r = m, five boxes S, S, M, S, M with exponents 2, 4, 5, 10, 11. Bottom: reading one trace, S M stands for a 1 and a lone S for a 0, so S M, S, S M, S M reads back as 1011.](figures/sm-sequence.svg)

*Figure 1. Left-to-right square-and-multiply on $d = 11$. The operation sequence spells out the exponent.*

The program below records the sequence and then reads the exponent back from the sequence alone. It runs on the example's real private exponent $d = 2753$, applied to the ciphertext 2790.

```python title="sqmul.py"
# Left-to-right square-and-multiply that records its operations.
def power(m, d, n):
    r, ops = 1, ""
    for bit in bin(d)[2:]:               # most significant bit first
        r = r * r % n
        ops += "S"
        if bit == "1":                   # a multiplication only for a 1 bit
            r = r * m % n
            ops += "M"
    return r, ops

def read_bits(ops):                      # what the sequence alone reveals
    return ops.replace("SM", "1").replace("S", "0")

N, c = 3233, 2790                        # the toy RSA modulus and ciphertext
for d in (0b1011, 2753):
    r, ops = power(c, d, N)
    bits = read_bits(ops)
    print(f"d = {d} = 0b{d:b}: {ops.count('S')} S and {ops.count('M')} M,"
          f" result {r}, pow agrees: {r == pow(c, d, N)}")
    print("  sequence:", " ".join(ops))
    print(f"  read back: {bits} = {int(bits, 2)}")
```

```text id="sqmul-out"
d = 11 = 0b1011: 4 S and 3 M, result 1805, pow agrees: True
  sequence: S M S S M S M
  read back: 1011 = 11
d = 2753 = 0b101011000001: 12 S and 5 M, result 65, pow agrees: True
  sequence: S M S S M S S M S M S S S S S S M
  read back: 101011000001 = 2753
```

Decryption returns 65, and the 17 operations spell out the private key. In general, an $n$-bit exponent costs $n$ squarings and $\mathrm{HW}(d)$ multiplications, where $\mathrm{HW}(d)$, the [Hamming weight](/aes-inside-out#first-round) of $d$, is the number of 1 bits (one fewer of each when starting from $r = m$). A random 2048-bit exponent has about 1024 one bits, so a private-key operation is about 3072 modular multiplications of 2048-bit numbers.

The leak is in the control flow: whether a multiplication happens depends on a secret bit. Any channel that separates the two operations, or measures the gaps between them, reads the key the way the program does. One power trace shows it in [simple power analysis](/simple-power-analysis). Even where a squaring and a multiplication draw similar current, a multiplication reads the operand $m$ and a squaring does not, and the length of the gaps differs. The total time grows with $\mathrm{HW}(d)$, which feeds [timing attacks](/timing-attacks-on-software), and the code executed for each operation leaves traces in the cache, which [cache attacks on public-key code](/cache-attacks-on-public-key-code) read. The right-to-left variant, which squares the base at every step and [multiplies the result for each 1 bit](/cryptography-for-operating-systems#square-and-multiply), has the same branch and the same leak.

> [!DEFINITION] Left-to-right binary exponentiation
> For $d = (d_{n-1} \ldots d_1 d_0)_2$ with $d_{n-1} = 1$: set $r \leftarrow m$; for $i = n-2$ down to 0, set $r \leftarrow r^2 \bmod N$, and if $d_i = 1$, set $r \leftarrow r \cdot m \bmod N$. The result is $m^d \bmod N$ after $n-1$ squarings and $\mathrm{HW}(d) - 1$ multiplications.

<Quiz id="q1" />

## Decrypting with the Chinese remainder theorem {#crt}

The owner of the private key knows $p$ and $q$, and can work modulo each prime separately, where the numbers are half as long. Fermat's little theorem lets the exponent shrink as well: modulo $p$, $c^d \equiv c^{d \bmod (p-1)}$. Almost every RSA implementation decrypts and signs this way, and the PKCS #1 standard stores the private key as the five numbers $(p, q, d_p, d_q, q^{-1} \bmod p)$ for this purpose.

For the toy key, $d_p = 2753 \bmod 60 = 53$, $d_q = 2753 \bmod 52 = 49$, and $q^{-1} \bmod p = 38$, since $53 \cdot 38 = 2014 = 33 \cdot 61 + 1$. To decrypt $c = 2790$:

1. Reduce the ciphertext: $c_p = 2790 \bmod 61 = 45$ and $c_q = 2790 \bmod 53 = 34$.
2. Exponentiate each half: $m_p = 45^{53} \bmod 61 = 4$ and $m_q = 34^{49} \bmod 53 = 12$.
3. Recombine with Garner's formula, which finds the number below $N$ that is $m_p$ modulo $p$ and $m_q$ modulo $q$:

$$
\begin{aligned}
h &= q^{-1}(m_p - m_q) \bmod p\\
  &= 38 \cdot (4 - 12) \bmod 61 = 1,\\
m &= m_q + h\,q = 12 + 53 = 65.
\end{aligned}
$$

![A flow from c = 2790 at the top, splitting into two branches. Left: reduce modulo p = 61 to get 45, then d_p = 53 and m_p = 45 to the 53 modulo 61 = 4. Right: reduce modulo q = 53 to get 34, then d_q = 49 and m_q = 34 to the 49 modulo 53 = 12. The branches join in Garner's step, h = 38 times (4 minus 12) modulo 61 = 1, where 38 is the inverse of q modulo p stored with the key. At the bottom, m = m_q + h q = 12 + 1 times 53 = 65.](figures/crt-flow.svg)

*Figure 2. CRT decryption of the toy ciphertext: two half-size exponentiations and one recombination.*

<details><summary>Full program</summary>

```python title="rsa_crt.py"
# Toy RSA (far too small to be secure) with CRT decryption and Garner's recombination.
p, q, e = 61, 53, 17
N, phi = p * q, (p - 1) * (q - 1)
d = pow(e, -1, phi)                       # private exponent: e*d = 1 (mod phi)
print(f"N = {N}, phi = {phi}, d = {d}")

m = 65
c = pow(m, e, N)
print(f"encrypt {m} -> c = {c}; decrypt c^d mod N -> {pow(c, d, N)}")

# CRT: two half-size exponentiations with reduced exponents, then recombine
dp, dq = d % (p - 1), d % (q - 1)
q_inv = pow(q, -1, p)                     # precomputed with the key
cp, cq = c % p, c % q
mp, mq = pow(cp, dp, p), pow(cq, dq, q)
h = q_inv * (mp - mq) % p                 # Garner's step
print(f"dp = {dp}, dq = {dq}, q_inv = {q_inv}")
print(f"c mod p = {cp}, c mod q = {cq}")
print(f"mp = {mp}, mq = {mq}, h = {h}, m = mq + h*q = {mq + h * q}")
```

```text id="rsa-crt-out"
N = 3233, phi = 3120, d = 2753
encrypt 65 -> c = 2790; decrypt c^d mod N -> 65
dp = 53, dq = 49, q_inv = 38
c mod p = 45, c mod q = 34
mp = 4, mq = 12, h = 1, m = mq + h*q = 65
```

</details>

**How much faster.** Let $N$ have $k$ bits. Schoolbook multiplication of two $k$-bit numbers, with its reduction, costs about $a k^2$ word operations for some constant $a$, and an exponent of $k$ bits needs about $1.5k$ multiplications, so one exponentiation costs about $1.5\,a k^3$. Each CRT half uses $k/2$-bit numbers and a $k/2$-bit exponent:

$$
\begin{aligned}
\text{one half} &\approx 1.5\,a \left(\tfrac{k}{2}\right)^3 = \tfrac{1}{8} \cdot 1.5\,a k^3,\\
\text{two halves} &\approx \tfrac{1}{4} \cdot 1.5\,a k^3.
\end{aligned}
$$

CRT is therefore about 4 times faster, and the recombination costs only one multiplication. With Karatsuba multiplication, whose cost grows as $k^{1.585}$, each half costs $(1/2)^{2.585} \approx 0.167$ of the whole and the gain falls to about 3. A design with two exponentiation engines can also run the halves in parallel.

**Why CRT is the favourite fault target.** If a fault corrupts one half, say $m_p$, while $m_q$ stays correct, the output is still right modulo $q$ and wrong modulo $p$. For a faulty signature $s'$ on a message $m$, $s'^e - m$ is then divisible by $q$ and not by $p$, so $\gcd(s'^e - m, N) = q$, and one faulty signature factors the modulus. Boneh, DeMillo and Lipton described the attack in 1997 (EUROCRYPT) using a correct and a faulty signature of the same message, with $\gcd(s - s', N) = q$. Arjen Lenstra observed that the faulty signature alone suffices when $m$ is known, which is the version above. The chapter on [fault attacks on public-key cryptography](/fault-attacks-on-rsa-and-ecc) works it on these numbers, with its defences. The simplest defence checks the result with the public exponent before releasing it. With $e = 65537$ that is 17 full-size multiplications, about 2% of the 768 full-size equivalents a 2048-bit CRT signature costs (counting a half-size multiplication as a quarter of a full one).

<Quiz id="q2" />

## Montgomery multiplication {#montgomery}

Each of the thousands of steps above multiplies two $k$-bit numbers and reduces the $2k$-bit product modulo $N$. Reduction is a division, the slowest arithmetic operation in hardware: a divider estimates each quotient digit, corrects it when the estimate is wrong, and takes many cycles. In 1985 Peter Montgomery showed how to reduce without dividing by $N$. The method divides by a power of two $R = 2^k > N$ instead, which hardware does with a shift.

**The representation.** Choose $R$ with $\gcd(R, N) = 1$ and $R > N$. Represent each number $a$ by $\bar a = aR \bmod N$, its Montgomery form. The product of two forms carries one factor $R$ too many, $\bar a \bar b = abR^2$, so after each multiplication the hardware applies Montgomery reduction (REDC), which computes $TR^{-1} \bmod N$:

> [!DEFINITION] Montgomery reduction (REDC)
> Precompute $N' = -N^{-1} \bmod R$. For $0 \le T < NR$:
>
> 1. $m \leftarrow (T \bmod R)\,N' \bmod R$
> 2. $t \leftarrow (T + mN)/R$
> 3. if $t \ge N$, then $t \leftarrow t - N$
>
> The result is $t = TR^{-1} \bmod N$. Then $\mathrm{REDC}(\bar a \bar b) = abR \bmod N$, the Montgomery form of the product.

Step 1 chooses $m$ so that $T + mN \equiv T - T \equiv 0 \pmod R$; adding a multiple of $N$ does not change the value modulo $N$, and the sum ends in zeros, so the division in step 2 is exact and is only a shift. The size bound explains step 3. With inputs below $N$, $T < N^2$ and $m < R$, so

$$
t < \frac{N^2 + RN}{R} = N\left(\frac{N}{R} + 1\right) < 2N.
$$

One subtraction is always enough. The only divisions are by $R$, and $\bmod R$ keeps the low $k$ bits.

**A decimal example.** People find decimal digits easier to drop than bits, so take $N = 97$ and $R = 100$. Then $N' = 67$, since $97 \cdot 67 = 6499 \equiv -1 \pmod{100}$. To multiply $12 \cdot 30$ modulo 97, convert both: $\bar a = 1200 \bmod 97 = 36$ and $\bar b = 3000 \bmod 97 = 90$. Figure 3 reduces their product.

![Five steps of REDC with N = 97, R = 100 and N' = 67, because 97 times 67 = 6499, which is minus 1 modulo 100. Step 1: T = A times B = 36 times 90 = 3240. Step 2: m = 40 times 67 mod 100 = 80, where 40 is T mod R. Step 3: T + mN = 3240 + 7760 = 11000. Step 4: divide by R to get t = 110. Step 5, highlighted: 110 is at least 97, so t = 110 minus 97 = 13. At the bottom, 13 = 12 times 30 times 100 mod 97, and a note that step 5 depends on the data.](figures/redc.svg)

*Figure 3. One Montgomery reduction. Only the low digits of $T$ are needed to find $m$, and the division by $R$ drops two zeros.*

The result 13 is the Montgomery form of $12 \cdot 30 \bmod 97 = 69$; one more REDC converts it back. The program repeats this example and a second one, $7 \cdot 9$, where no subtraction is needed.

```python title="montgomery.py"
# Montgomery multiplication: REDC on small numbers, with the final-subtraction flag.
def redc(T, N, R, Np):
    m = (T % R) * Np % R               # makes T + m*N a multiple of R
    t = (T + m * N) // R               # exact division: drop the low digits
    extra = t >= N
    if extra:
        t = t - N                      # the conditional final subtraction
    return t, extra, m

N, R = 97, 100                         # decimal R: "mod R" and "/R" cut digits
Np = -pow(N, -1, R) % R                # N' with N * N' = -1 (mod R)
print(f"N = {N}, R = {R}, N' = {Np}")
for a, b in ((12, 30), (7, 9)):
    A, B = a * R % N, b * R % N        # into Montgomery form
    T = A * B
    P, extra, m = redc(T, N, R, Np)    # P = a*b*R mod N
    back = redc(P, N, R, Np)[0]        # out of Montgomery form
    print(f"{a} x {b}: A = {A}, B = {B}, T = {T}, m = {m},"
          f" T + mN = {T + m * N}")
    print(f"  REDC = {P}, extra subtraction: {extra};"
          f" result {back}, check {a * b % N}")
```

```text id="montgomery-out"
N = 97, R = 100, N' = 67
12 x 30: A = 36, B = 90, T = 3240, m = 80, T + mN = 11000
  REDC = 13, extra subtraction: True; result 69, check 69
7 x 9: A = 21, B = 27, T = 567, m = 89, T + mN = 9200
  REDC = 92, extra subtraction: False; result 63, check 63
```

Converting in and out costs one Montgomery multiplication each (multiplying by the precomputed $R^2 \bmod N$ converts in, and REDC alone converts out). An exponentiation converts the base once, performs its roughly 3072 steps in Montgomery form and converts once at the end, so the conversions cost almost nothing. RSA engines, ECC field multipliers and most big-number libraries work this way.

**What the engine costs.** A hardware Montgomery multiplier works on words of $w$ bits. With $s$ words per number, the word-serial method in the box below needs $2s^2 + s$ word multiplications per Montgomery product, as Koç, Acar and Kaliski counted in 1996 (IEEE Micro). A 2048-bit modulus on a 32-bit multiplier has $s = 64$, so one product takes 8256 word multiplications and an exponentiation of about 3072 products takes about 25.4 million. An engine that completes one word multiplication per cycle at 100 MHz therefore needs about 0.25 s for a 2048-bit private-key operation without CRT. With CRT, each half has $s = 32$ and the total falls to about 6.4 million word multiplications, or 64 ms. Those durations are what a timing attacker measures, and the cycle-level variations inside them are the subject of the next section.

> [!DEEPER] Going deeper
> Hardware and software do not reduce a 2048-bit $T$ in one step. They process $R = 2^{wn}$ one word of $w$ bits at a time: for each word, compute a one-word $m_i = t_0 N' \bmod 2^w$ from the lowest word of the running sum (with $N' = -N^{-1} \bmod 2^w$, a single word), add $m_i N$ and shift by one word. Interleaving these steps with the multiplication gives the word-serial algorithms used by RSA coprocessors, which need one $w \times w$ multiplier and a carry chain. Each word step is data-independent; only the final comparison and subtraction depend on the operands.

### The final subtraction leaks {#final-subtraction}

Step 3 of REDC runs only for some operands, so the time of a Montgomery multiplication depends on its inputs. In 2000, Schindler (CHES) worked out how often it happens for random inputs: in a squaring with probability about $N/(3R)$, and in a multiplication by a fixed operand $\bar b$ with probability about $\bar b/(2R)$. The program in the box below measures both on $N = 3233$ and $R = 2^{12} = 4096$, and counts the extra subtractions in $c^{2753}$ for every possible ciphertext.

<details><summary>Full program</summary>

```python title="extra.py"
# How often does the final subtraction happen? Montgomery products of random
# inputs with N = 3233 and R = 2^12, compared with Schindler's formulas.
import random
from collections import Counter

N, R = 3233, 4096
Np = -pow(N, -1, R) % R
rng = random.Random(2026)              # fixed seed: the same counts every run
TRIALS = 200_000

def mont(T):                           # REDC: (result, was there a subtraction?)
    t = (T + (T % R) * Np % R * N) // R
    return (t - N, True) if t >= N else (t, False)

sq = sum(mont(x * x)[1] for x in (rng.randrange(N) for _ in range(TRIALS)))
print(f"squarings: {sq / TRIALS:.4f} (N/3R = {N / (3 * R):.4f})")
for B in (500, 3000):                  # multiplications by a fixed operand B
    mu = sum(mont(rng.randrange(N) * B)[1] for _ in range(TRIALS))
    print(f"multiply by {B}: {mu / TRIALS:.4f} (B/2R = {B / (2 * R):.4f})")

def count(c, d):                       # extra subtractions in one c^d
    A, r, n = c * R % N, R % N, 0      # r starts as 1 in Montgomery form
    for bit in bin(d)[2:]:
        r, x = mont(r * r)
        n += x
        if bit == "1":
            r, x = mont(r * A)
            n += x
    return n

hist = Counter(count(c, 2753) for c in range(1, N))
print("extra subtractions in c^2753 over every c:", dict(sorted(hist.items())))
```

```text id="extra-out"
squarings: 0.2686 (N/3R = 0.2631)
multiply by 500: 0.0594 (B/2R = 0.0610)
multiply by 3000: 0.3645 (B/2R = 0.3662)
extra subtractions in c^2753 over every c: {0: 18, 1: 86, 2: 368, 3: 791, 4: 912, 5: 632, 6: 327, 7: 79, 8: 18, 9: 1}
```

</details>

The simulated frequencies are 0.2686 for squarings against the predicted 0.2631, and 0.0594 and 0.3645 for multiplications by 500 and 3000 against 0.0610 and 0.3662; the small gap for squarings comes from the tiny modulus. Over all 3232 ciphertexts, the number of extra subtractions in one decryption ranges from 0 to 9. The decryption time therefore varies with the ciphertext, and the way it varies depends on which multiplications the exponent performs. Kocher's 1996 timing attack (CRYPTO) used this kind of variation to recover exponent bits one by one. Schindler turned it against CRT implementations, and the [timing-attacks chapter](/timing-attacks-on-software) works through both.

There are three defences. The first computes $t - N$ every time and selects the right value with a mask derived from the borrow, so every reduction takes the same time. The second removes the subtraction entirely, as Walter showed in 1999 (Electronics Letters): with $R > 4N$, inputs below $2N$ give $T < 4N^2$, and

$$
t < \frac{4N^2 + RN}{R} = N\left(\frac{4N}{R} + 1\right) < 2N,
$$

so every value can stay below $2N$ without a subtraction, and one subtraction at the very end finishes the job. The cost is two more bits in $R$. The third, blinding, randomises the operand before exponentiating, so the attacker no longer knows what is being multiplied; exponent blinding, which uses $d + r\varphi(N)$ for a fresh random $r$, also changes the exponent's bits on every run.

<Quiz id="q3" />

## Windowed exponentiation {#windows}

Square-and-multiply performs a multiplication for half the bits on average. Processing several bits at once reduces that number, at the cost of a small table, and changes what leaks.

**Fixed window.** Split $d$ into digits of $w$ bits and precompute $m^0, m^1, \ldots, m^{2^w - 1}$. For each digit, square $w$ times and multiply once by the table entry for that digit. With $w = 4$, $d = 2753$ splits into the digits $1010$, $1100$, $0001$, that is 10, 12 and 1, and the sequence is four squarings and a multiplication by $m^{10}$, four and a multiplication by $m^{12}$, four and a multiplication by $m^{1}$. If a zero digit also multiplies, by $m^0 = 1$, the sequence is the same for every exponent, so the order of operations leaks nothing. The secret moves into the table index: which entry is read depends on the digit, and the address of that read is visible to [cache attacks](/cache-attacks-on-public-key-code). Constant-time code therefore reads every entry and keeps the wanted one with masks.

**Sliding window.** Windows are placed only where they start and end with a 1 bit, and runs of zeros between them cost one squaring per bit. Every window value is odd, so the table holds only the $2^{w-1}$ odd powers. For $d = 2753 = 101011000001_2$ and $w = 4$, the windows are $101$, $11$ and $1$, separated by zeros, and the sequence is

$$
\begin{aligned}
&\mathrm{S\,S\,S}\ \mathrm{M}_5\ \ \mathrm{S}\ \ \mathrm{S\,S}\ \mathrm{M}_3\\
&\mathrm{S\,S\,S\,S\,S}\ \ \mathrm{S}\ \mathrm{M}_1,
\end{aligned}
$$

where $\mathrm{M}_j$ multiplies by $m^j$. On a random 2048-bit exponent the program in the box below counts:

| Method, $w = 4$ | Squarings | Multiplications | Table | Total |
|---|---|---|---|---|
| Binary | 2048 | 1005 | 0 | 3053 |
| Fixed window | 2048 | 512 | 14 | 2574 |
| Sliding window | 2048 | 414 | 8 | 2470 |

The counts include the trivial operations on $r = 1$ at the start. The sliding window does the fewest multiplications, about $n/(w+1)$, and its table costs 8 products where the fixed window's costs 14.

<details><summary>Full program</summary>

```python title="windows.py"
# Operation sequences and counts: binary, fixed-window and sliding-window
# exponentiation (left to right). Only the sequences matter, so no arithmetic.
import random

def binary(d):                         # S per bit, M per 1 bit (from r = 1)
    return [op for b in bin(d)[2:] for op in (["S", "M"] if b == "1" else ["S"])]

def fixed(d, w):                       # w squarings, then one multiply per digit
    bits = bin(d)[2:]
    bits = "0" * (-len(bits) % w) + bits
    ops = []
    for i in range(0, len(bits), w):
        ops += ["S"] * w + ["M%d" % int(bits[i:i + w], 2)]  # M0 multiplies by 1
    return ops

def sliding(d, w):                     # windows start and end with a 1 bit
    bits, ops, i = bin(d)[2:], [], 0
    while i < len(bits):
        if bits[i] == "0":
            ops.append("S"); i += 1
            continue
        j = min(i + w, len(bits))
        while bits[j - 1] == "0":      # shrink until the window ends in 1
            j -= 1
        ops += ["S"] * (j - i) + ["M%d" % int(bits[i:j], 2)]
        i = j
    return ops

def counts(ops):
    s = sum(op == "S" for op in ops)
    return s, len(ops) - s

d = 2753
print("binary     :", " ".join(binary(d)))
print("fixed w=4  :", " ".join(fixed(d, 4)))
print("sliding w=4:", " ".join(sliding(d, 4)))

rng = random.Random(2026)              # fixed seed: one random 2048-bit exponent
D = rng.getrandbits(2048) | (1 << 2047)
w = 4
for name, ops, table in (("binary", binary(D), 0),
                         ("fixed w=4", fixed(D, w), 2**w - 2),
                         ("sliding w=4", sliding(D, w), 2**(w - 1))):
    s, m = counts(ops)
    print(f"{name:12s}: {s} S, {m} M, table {table} products, total {s + m + table}")
```

```text id="windows-out"
binary     : S M S S M S S M S M S S S S S S M
fixed w=4  : S S S S M10 S S S S M12 S S S S M1
sliding w=4: S S S M5 S S S M3 S S S S S S M1
binary      : 2048 S, 1005 M, table 0 products, total 3053
fixed w=4   : 2048 S, 512 M, table 14 products, total 2574
sliding w=4 : 2048 S, 414 M, table 8 products, total 2470
```

</details>

The sliding window's sequence is irregular again. Each multiplication marks a window whose last bit is 1, and the number of squarings between two multiplications limits how the bits in between can look. For years the accepted estimate was that this pattern reveals only about 40% of the exponent bits for $w = 4$ and 33% for $w = 5$, too few to matter. In 2017 Bernstein, Breitner, Genkin, Groot Bruinderink, Heninger, Lange, van Vredendaal and Yarom (CHES) showed that the left-to-right sliding window leaks considerably more, because the windows are chosen from the most significant end. They recovered full RSA-1024 keys from Libgcrypt using the pattern alone, and the attack was efficient for 13% of RSA-2048 keys. The fixed window with a masked table read is the regular choice; the sliding window is faster but leaks through its sequence.

<Quiz id="q4" />

## Elliptic-curve scalar multiplication {#ecc}

Elliptic curves give the same security with much smaller numbers: the NIST curve P-256 works with 256-bit values and gives 128 bits of security, where RSA needs 3072 bits ([security strength](/crypto-essentials-for-hardware-security#strength)). The secret is an integer $k$ and the expensive operation is the **scalar multiplication** $kP = P + P + \cdots + P$.

An elliptic curve over a prime field $\mathbb{F}_p$ is the set of points $(x, y)$ with $y^2 = x^3 + ax + b \bmod p$, plus a point at infinity $O$ that acts as zero. Over the real numbers, the sum of two points has a picture: draw the line through $P$ and $Q$, find the third point where it meets the curve, and reflect it in the $x$-axis. Doubling uses the tangent at $P$. The same formulas, computed modulo $p$, define the addition on the finite set of points:

$$
\begin{aligned}
\lambda &= \frac{y_2 - y_1}{x_2 - x_1} \quad (P \ne Q),\\
\lambda &= \frac{3x_1^2 + a}{2y_1} \quad (P = Q),\\
x_3 &= \lambda^2 - x_1 - x_2,\\
y_3 &= \lambda(x_1 - x_3) - y_1.
\end{aligned}
$$

The toy curve here is $y^2 = x^3 + x + 4$ over $\mathbb{F}_{97}$. It has 88 points with coordinates plus $O$, 89 in all. Since 89 is prime, every point other than $O$ generates the whole group. Take $G = (0, 2)$. To double it, $\lambda = (3 \cdot 0 + 1)/(2 \cdot 2) = 4^{-1} \bmod 97 = 73$, since $4 \cdot 73 = 292 = 3 \cdot 97 + 1$. Then $x_3 = 73^2 - 0 - 0 \bmod 97 = 91$ and $y_3 = 73(0 - 91) - 2 \bmod 97 = 48$, so $2G = (91, 48)$.

![Top panel: the real curve y squared = x cubed + x + 4, a single smooth branch. A straight line passes through P and Q and meets the curve a third time at a point labelled minus (P + Q); a dashed vertical line drops from it to its mirror image, labelled P + Q. Bottom panel: a square grid from 0 to 96 on both axes with 88 scattered dots, the points of the same equation modulo 97, and four highlighted dots labelled G, 2G, 3G and 13G.](figures/toy-curve.svg)

*Figure 4. The chord rule over the real numbers (top) and the same equation over the integers modulo 97 (bottom), where the curve is a scattered set of points.*

**Problem.** Compute $3G = G + 2G$ on the toy curve.

> [!SOLUTION] Show solution
>
> 1. The points differ, so use the chord slope. With $G = (0, 2)$ and $2G = (91, 48)$:
>
>    $$\lambda = \frac{48 - 2}{91 - 0} = 46 \cdot 91^{-1} \bmod 97.$$
>
> 2. $91 \equiv -6$ and $6 \cdot 81 = 486 = 5 \cdot 97 + 1$, so $91^{-1} \equiv -81 \equiv 16$. Then $\lambda = 46 \cdot 16 = 736 \equiv 57$.
>
> 3. $x_3 = 57^2 - 0 - 91 = 3249 - 91 = 3158 \equiv 54$, since $3158 - 32 \cdot 97 = 54$.
>
> 4. $y_3 = 57(0 - 54) - 2 = -3080 \equiv 24$, since $3080 = 31 \cdot 97 + 73$ and $-73 \equiv 24$.
>
>    So $3G = (54, 24)$, which the program below confirms.

**Double-and-add** is square-and-multiply with the operations renamed: for each bit of $k$ after the leading 1, double (D), and if the bit is 1, add $P$ (A). For $k = 13 = 1101_2$ the sequence is D A D D A, and the multiples held are $2G, 3G, 6G, 12G, 13G$. It leaks exactly as square-and-multiply does: the sequence spells $k$. The program computes $13G$ by double-and-add and by the Montgomery ladder of the next section.

```python title="ecc.py"
# Double-and-add and the Montgomery ladder for k = 13 on the toy curve.
from toycurve import G, add, n, on_curve

def double_and_add(k, P):
    R, ops = P, ""
    for bit in bin(k)[3:]:              # the leading 1 bit is R = P
        R, ops = add(R, R), ops + "D"
        if bit == "1":
            R, ops = add(R, P), ops + "A"
    return R, ops

def ladder(k, P):                       # invariant: R1 - R0 = P
    R0, R1, ops = P, add(P, P), ""
    for bit in bin(k)[3:]:
        if bit == "1":
            R0, R1 = add(R0, R1), add(R1, R1)
        else:
            R0, R1 = add(R0, R0), add(R0, R1)
        ops += "AD"                     # one addition, one doubling per bit
    return R0, ops

G2 = add(G, G)
print(f"{n} points; G = {G}, 2G = {G2}, 3G = {add(G2, G)}, on curve: {on_curve(G2)}")
for name, f in (("double-and-add", double_and_add), ("ladder", ladder)):
    Q, ops = f(13, G)
    print(f"{name:15s} 13G = {Q}, sequence {' '.join(ops)}")
```

```text id="ecc-out"
89 points; G = (0, 2), 2G = (91, 48), 3G = (54, 24), on curve: True
double-and-add  13G = (41, 75), sequence D A D D A
ladder          13G = (41, 75), sequence A D A D A D
```

<details><summary>Full program: the toy-curve module</summary>

```python title="toycurve.py"
# The toy curve y^2 = x^3 + x + 4 over F_97. It has 89 points (a prime), so every
# point except O generates the whole group. Far too small to be secure.
p, a, b = 97, 1, 4
n = 89                                  # number of points, a prime
G = (0, 2)                              # base point
O = None                                # the point at infinity

def on_curve(P):
    return P is O or (P[1] ** 2 - P[0] ** 3 - a * P[0] - b) % p == 0

def add(P, Q):                          # chord-and-tangent addition
    if P is O:
        return Q
    if Q is O:
        return P
    if P[0] == Q[0] and (P[1] + Q[1]) % p == 0:
        return O                        # P + (-P) = O
    if P == Q:                          # doubling: slope of the tangent
        lam = (3 * P[0] ** 2 + a) * pow(2 * P[1], -1, p) % p
    else:                               # addition: slope of the chord
        lam = (Q[1] - P[1]) * pow(Q[0] - P[0], -1, p) % p
    x = (lam * lam - P[0] - Q[0]) % p
    return (x, (lam * (P[0] - x) - P[1]) % p)

def mul(k, P):                          # k*P with the ladder (see ecc.py)
    R0, R1 = O, P
    for bit in bin(k)[2:]:
        if bit == "1":
            R0, R1 = add(R0, R1), add(R1, R1)
        else:
            R0, R1 = add(R0, R0), add(R0, R1)
    return R0
```

</details>

Real implementations differ from the toy in one way that matters for leakage. Each $\lambda$ needs a field inversion, which costs as much as dozens of multiplications, so implementations keep points in projective coordinates, where a point carries a third coordinate and inversions are postponed to the very end. A doubling and an addition then use different numbers of field multiplications and squarings, so they last different times and draw current differently, just as S and M do. The special cases of the formulas ($P = Q$, $P = -Q$, a point equal to $O$) are branches too.

<Quiz id="q5" />

## The Montgomery ladder {#ladder}

Montgomery described the ladder in 1987 to speed up factoring with elliptic curves. In 2002, Joye and Yen (CHES) studied it as a defence and showed it works for any group, including RSA exponentiation. Their threat model is an attacker who can see the sequence of operations, through simple power analysis or timing, and who may also inject faults.

**The mechanism.** Keep two registers that always differ by $P$: $R_0 = jP$ and $R_1 = (j+1)P$, starting with $j = 1$. For each bit after the leading 1:

- if the bit is 1: $R_0 \leftarrow R_0 + R_1$ and $R_1 \leftarrow 2R_1$, so $j \to 2j+1$;
- if the bit is 0: $R_1 \leftarrow R_0 + R_1$ and $R_0 \leftarrow 2R_0$, so $j \to 2j$.

Either way the step performs one addition and one doubling, and $R_1 - R_0 = P$ still holds. The bit only decides which register receives which result. For $k = 13$, the pair goes from $(G, 2G)$ to $(3G, 4G)$, $(6G, 7G)$ and $(13G, 14G)$, and the program above prints the regular sequence A D A D A D with the same $13G = (41, 75)$.

![Two rows for k = 13 = 1101. Top, double-and-add: the boxes D, A under bit 1, D under bit 0, and D, A under bit 1, with the multiples 2G, 3G, 6G, 12G, 13G; the sequence shows the bits. Bottom, the Montgomery ladder: A, D under each of the bits 1, 0, 1, with the register pair (R0, R1) going from (G, 2G) to (3G, 4G), (6G, 7G) and (13G, 14G). A note says one A and one D happen for every bit and R1 minus R0 = G throughout.](figures/ladder.svg)

*Figure 5. The same scalar by double-and-add and by the ladder. Only the ladder's sequence is independent of the bits.*

**The cost.** For a 256-bit scalar with its top bit set, the ladder performs 255 additions and 255 doublings, 510 operations, where double-and-add performs 255 doublings and on average 127.5 additions, 382.5 in all. Regularity therefore costs about a third more operations. For RSA the ladder is $R_0 = m^j$, $R_1 = m^{j+1}$, with one multiplication and one squaring per bit.

**Ladder or dummy operations.** A cheaper way to make the sequence regular is square-and-multiply-always: perform the multiplication for every bit and throw the result away when the bit is 0. It defeats simple power analysis but opens a fault attack. If an attacker corrupts the multiplication at one step and the output is still correct, that multiplication was a dummy, so the bit was 0. Yen and Joye described these **safe-error** attacks in 2000 (IEEE Transactions on Computers). The ladder has no dummy operations, since every result is used, so a fault in any step before the last corrupts the output; in the last step the new $R_1$ is discarded, which is one more reason for the check below. Its invariant also gives a cheap consistency check: at the end, $R_1 - R_0$ must equal $P$ (for RSA, $R_1 / R_0$ must equal $m$), and a device can refuse to release a result that fails the check.

**What the ladder does not hide.** Joye and Yen's regularity is a property of the operation sequence. Three things can still leak:

1. **The choice of register.** Code that branches on the bit, or that uses the bit to pick which register's address to write, leaks through the [branch predictor](/branch-predictors-for-attackers), the [cache](/caches-for-attackers) or the power drawn by address lines. Constant-time implementations use a conditional swap computed with masks: swap $R_0$ and $R_1$ when the bit is 1, perform the same two operations, and swap back. The swap is not free of leakage either: its mask is all zeros or all ones depending on the bit, and on small devices the power drawn by that mask can reveal the bit in one trace (Nascimento, Chmielewski, Oswald and Schwabe, SAC 2016), so hardware designs also randomise the registers or the mask.
2. **The number of iterations.** A loop that starts at the scalar's highest 1 bit runs fewer times for a small scalar. In 2011 Brumley and Tuveri (ESORICS) showed that OpenSSL's ladder for curves over binary fields did this, so the signing time revealed the nonce's length, and a lattice computation over many signatures recovered the ECDSA private key of a TLS server. The fix gives every scalar the same length, for example by adding the group order $n$, or $2n$, to $k$ before the loop.
3. **The values themselves.** Every register holds data derived from the key, and statistical [power analysis](/differential-power-analysis) can read it from many traces. Randomised projective coordinates and scalar blinding, which uses $k + rn$ for a fresh random $r$, address that.

<Quiz id="q6" />

## ECDSA and the per-signature nonce {#ecdsa}

The Elliptic Curve Digital Signature Algorithm, specified in FIPS 186-5, signs with a private key $d$, an integer modulo the group order $n$, and publishes $Q = dG$. To sign a message with hash $h$, the signer:

1. picks a fresh secret **nonce** $k$ in $[1, n-1]$, which, unlike the [nonce of a cipher mode](/crypto-essentials-for-hardware-security#nonces), must also stay secret;
2. computes $r = x(kG) \bmod n$, the $x$-coordinate of $kG$;
3. computes $s = k^{-1}(h + rd) \bmod n$, and outputs $(r, s)$.

A verifier computes $w = s^{-1}$ and $X = (hw)G + (rw)Q$, and accepts if $x(X) \bmod n = r$. It works because $hw + rwd = w(h + rd) = k$, so $X = kG$.

The equation for $s$ is linear in the two secrets, so the nonce is as sensitive as the key. Anyone who learns $k$ for one signature solves for the key:

$$
d = r^{-1}(sk - h) \bmod n.
$$

The scalar multiplication $kG$ in step 2 must therefore hide $k$ as carefully as RSA hides $d$; every leak of the previous two sections leaks the key through the nonce.

**Reused nonce.** Two signatures made with the same $k$ share the same $r$, which anyone can see. Subtracting the two equations for $s$ cancels $rd$:

$$
\begin{aligned}
s_1 - s_2 &= k^{-1}(h_1 - h_2),\\
k &= \frac{h_1 - h_2}{s_1 - s_2} \bmod n.
\end{aligned}
$$

The program signs two toy hashes, 20 and 50, with the key $d = 29$ and the same nonce $k = 13$, then recovers both secrets from the public values.

```python title="ecdsa.py"
# Toy ECDSA on the 89-point curve, and what one reused nonce gives away.
from toycurve import G, add, mul, n

d = 29                                  # private key
Q = mul(d, G)                           # public key

def sign(h, k):                         # h: the message hash, k: the nonce
    r = mul(k, G)[0] % n
    s = pow(k, -1, n) * (h + r * d) % n
    return r, s

def verify(h, r, s):
    w = pow(s, -1, n)
    X = add(mul(h * w % n, G), mul(r * w % n, Q))
    return X is not None and X[0] % n == r

k = 13                                  # the same nonce for two messages
(r1, s1), (r2, s2) = sign(20, k), sign(50, k)
print(f"Q = {Q}; sig 1 (r, s) = ({r1}, {s1}), sig 2 = ({r2}, {s2})")
print("both verify:", verify(20, r1, s1) and verify(50, r2, s2))

k_found = (20 - 50) * pow(s1 - s2, -1, n) % n       # equal r: subtract
d_found = (s1 * k_found - 20) * pow(r1, -1, n) % n  # then solve for d
print(f"recovered nonce {k_found}, recovered private key {d_found}")
```

```text id="ecdsa-out"
Q = (31, 12); sig 1 (r, s) = (41, 4), sig 2 = (41, 20)
both verify: True
recovered nonce 13, recovered private key 29
```

By hand, $k = (20 - 50)/(4 - 20) = 30 \cdot 16^{-1} \bmod 89$. Since $16 \cdot 39 = 624 = 7 \cdot 89 + 1$, $k = 30 \cdot 39 \bmod 89 = 13$. Then $d = (4 \cdot 13 - 20) \cdot 41^{-1} = 32 \cdot 76 \bmod 89 = 29$. The $r$ of 41 is the $x$-coordinate of $13G = (41, 75)$ from the previous section.

**A few bits per signature.** The attacker does not need whole nonces. If each nonce leaks a few bits, for example its top bits through the loop length or its low bits through a cache line, every signature gives an approximate linear equation in $d$. Collecting enough of them is an instance of the hidden number problem, which lattice reduction solves. Nguyen and Shparlinski (Journal of Cryptology, 2002) recovered a 160-bit DSA key in a few minutes when the 3 least significant bits of the nonces were known for about 100 signatures; a follow-up paper showed the same for ECDSA. The chapter on [cache attacks on public-key code](/cache-attacks-on-public-key-code) explains the lattice step.

**Defences.** The nonce must be uniform, secret and never reused. FIPS 186-5 allows two ways to make it: from an approved random bit generator (the TRNG and DRBG of the [key lifecycle](/crypto-essentials-for-hardware-security#lifecycle)), or deterministically, as in RFC 6979, which derives $k$ with an HMAC-based generator from the private key and the message hash. A deterministic nonce cannot repeat across different messages and does not depend on the device's random number generator at boot. It brings a weakness of its own: signing the same message twice repeats the same computation, so an attacker who faults one run gets a correct and a faulty signature with the same $k$. Hedged designs mix fresh randomness into the deterministic derivation for that reason. The scalar multiplication itself must be constant time and fixed length, as described in the previous section.

<Quiz id="q7" />

## A last exercise: half a CRT key {#last-exercise}

A device decrypts with the toy key using CRT and square-and-multiply starting from $r = 1$. A power trace of the $m_p$ half shows the sequence S M S M S S M S S M. Find $d_p$, and show that $d_p$ alone factors $N = 3233$.

> [!SOLUTION] Show solution
>
> 1. Group the sequence: S M, S M, S, S M, S, S M. Each S M is a 1 and each lone S is a 0, so
>
>    $$d_p = 110101_2 = 32 + 16 + 4 + 1 = 53,$$
>
>    which matches the toy key's $d_p$.
>
> 2. Since $e\,d_p \equiv 1 \pmod{p-1}$, Fermat's little theorem gives $x^{e d_p} \equiv x \pmod p$ for every $x$. So $p$ divides $x^{e d_p} - x$, while $q$ usually does not.
>
> 3. Take $x = 2$ and work modulo $N$: $e\,d_p = 17 \cdot 53 = 901$ and $2^{901} \bmod 3233 = 1222$. Then
>
>    $$\gcd(1222 - 2,\ 3233) = \gcd(1220,\ 3233) = 61 = p,$$
>
>    and $q = 3233 / 61 = 53$. A leak from one half of a CRT computation is a leak of the whole key, which is why both halves need the same protection.

The next chapter returns to the symmetric side. [Cipher modes for memory and storage](/cipher-modes-for-memory-and-storage) puts the AES of [the previous chapter](/aes-inside-out#reference) to work on whole memory lines and disk sectors, and shows what happens when one of the [nonces](/crypto-essentials-for-hardware-security#nonces) of the essentials chapter repeats.

## Sources {#sources}

- Paar and Pelzl, *Understanding Cryptography*, Springer, 2010, chapters on RSA and elliptic curves.
- Menezes, van Oorschot and Vanstone, *Handbook of Applied Cryptography*, CRC Press, 1996, chapter 14 (efficient implementation).
- Montgomery, "Modular Multiplication Without Trial Division", *Mathematics of Computation*, 1985.
- Montgomery, "Speeding the Pollard and Elliptic Curve Methods of Factorization", *Mathematics of Computation*, 1987.
- Joye and Yen, "The Montgomery Powering Ladder", CHES 2002.
- Yen and Joye, "Checking Before Output May Not Be Enough Against Fault-Based Cryptanalysis", *IEEE Transactions on Computers*, 2000.
- Kocher, "Timing Attacks on Implementations of Diffie-Hellman, RSA, DSS, and Other Systems", CRYPTO 1996.
- Schindler, "A Timing Attack against RSA with the Chinese Remainder Theorem", CHES 2000.
- Walter, "Montgomery Exponentiation Needs No Final Subtractions", *Electronics Letters*, 1999.
- Koç, Acar and Kaliski, "Analyzing and Comparing Montgomery Multiplication Algorithms", *IEEE Micro*, 1996.
- Boneh, DeMillo and Lipton, "On the Importance of Checking Cryptographic Protocols for Faults", EUROCRYPT 1997.
- Joye, Lenstra and Quisquater, "Chinese Remaindering Based Cryptosystems in the Presence of Faults", *Journal of Cryptology*, 1999.
- Bernstein et al., "Sliding Right into Disaster: Left-to-Right Sliding Windows Leak", CHES 2017.
- Nascimento, Chmielewski, Oswald and Schwabe, "Attacking Embedded ECC Implementations Through cmov Side Channels", SAC 2016.
- Brumley and Tuveri, "Remote Timing Attacks Are Still Practical", ESORICS 2011.
- Nguyen and Shparlinski, "The Insecurity of the Digital Signature Algorithm with Partially Known Nonces", *Journal of Cryptology*, 2002.
- NIST FIPS 186-5, *Digital Signature Standard*, 2023; NIST SP 800-186, *Elliptic Curve Domain Parameters*, 2023; NIST SP 800-57 Part 1 Revision 5, 2020.
- IETF RFC 6979, *Deterministic Usage of DSA and ECDSA*, 2013; RFC 8017, *PKCS #1: RSA Cryptography Specifications*, 2016.
