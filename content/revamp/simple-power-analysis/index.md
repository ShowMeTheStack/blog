---
title: "Simple Power Analysis: Reading Operations From One Trace, and Regular Algorithms as the Defence"
slug: "simple-power-analysis"
date: "2026-12-24"
updated: "2026-12-24"
description: "A single power trace can show which operations a chip performed, and when the order of those operations follows a secret key, the trace spells out the key. This chapter reads an RSA exponent from one simulated trace, then tests the regular algorithms that defend against it and the chosen-input attacks that still get through."
tags: [hardware-security, side-channels, power-analysis, simple-power-analysis, rsa, square-and-multiply, montgomery-ladder, countermeasures]
series: "hardware-security"
series_order: 108
teaches: [hws-spa, hws-spa-on-exponentiation, hws-regular-algorithms-defence]
mentions: [hws-square-and-multiply, hws-montgomery-ladder, hws-safe-error-attack, hws-tvla, hws-hw-and-hd-models, hws-trace-filtering-and-averaging, hws-dpa-difference-of-means]
prerequisites: [power-measurement-setups, public-key-operations-in-hardware]
merged_from: []
---

Different instructions draw different current. A multiplier that is busy draws more than one that is idle, a loop that runs longer makes a longer stretch of activity, and a branch that is taken runs different code from one that is not. A power trace records all of this as a curve over time. If the program's sequence of operations depends on a secret, someone who can read the curve can read the secret, often from a single run.

This is **simple power analysis** (SPA). This chapter shows what one trace reveals, reads a 256-bit RSA exponent from one simulated trace, measures how noise and averaging change that, and then turns to the defence: algorithms whose sequence of operations is the same for every key. It ends by testing those algorithms and finding what they still leak. Every trace here comes from a small simulated device, and no real device is measured.

**Prerequisites:** [How power is measured](/power-measurement-setups), for traces, samples and averaging, and [Public-key operations as hardware sees them](/public-key-operations-in-hardware), for square-and-multiply and the Montgomery ladder.

## What one trace can show {#one-trace}

Kocher, Jaffe and Jun, who introduced power analysis in 1999 (CRYPTO), defined simple power analysis as directly interpreting the power measurements taken during a cryptographic operation. Their first figure was a trace of a smart card running DES, in which the 16 rounds of the cipher are clearly visible as repeated patterns. Zooming in on rounds 2 and 3, they could see the 28-bit key registers being rotated once in round 2 and twice in round 3. At the finest scale they compared two runs over seven clock cycles at 3.5714 MHz: in one a jump instruction was taken and in the other it was not, and the traces separate visibly at clock cycle 6.

Because a trace shows the sequence of instructions, SPA breaks any implementation whose execution path depends on secret data. The same paper lists the usual cases:

- **Key schedules.** DES rotates its key registers, and code that checks the bit shifted off the end with a conditional branch, so that a 1 can be wrapped around, runs different instructions for a 1 bit and a 0 bit.
- **Permutations.** Bit permutations written with branches draw different power for 0 and 1 bits.
- **Comparisons.** A comparison of a password or a tag that exits at the first mismatch shows where it stopped, in the trace as well as in the time.
- **Multipliers.** Modular multiplication circuits leak a great deal about their operands, often in proportion to the [Hamming weights](/why-power-leaks#hw-hd) involved.
- **Exponentiation.** A modular exponentiation that squares at every bit and multiplies only for 1 bits gives away the exponent if a squaring and a multiplication draw different power, take different times or are separated by different code.

The threat model is modest. The attacker holds the device, can measure its supply current during one operation or a few, and knows which algorithm it runs; that last assumption is the normal one in cryptography, since algorithms are public. She may or may not know the input, and in the strongest version she chooses it. She does not need many traces, a statistical model of the leakage or a guess at the key. That is what separates SPA from [differential power analysis](/differential-power-analysis), which collects many traces and uses statistics to pull out effects far smaller than the noise.

The same paper names the limit. Most hard-wired hardware implementations of symmetric ciphers vary so little from one key to another that SPA yields no key material, and those need DPA. The natural targets of SPA are software, microcode and public-key hardware, where long data-dependent sequences of operations are the normal way to compute.

The idea carries to larger processors, though less directly. An application core runs at gigahertz rates with many instructions in flight, so single instructions blur together, but a long public-key operation still has a visible rhythm at a much coarser scale. In 2016, Genkin, Pachmanov, Pipman, Tromer and Yarom (ACM CCS) extracted ECDSA signing keys from elliptic-curve code running on iOS phones, using a magnetic probe held near the phone or a power probe on its USB cable and a bandwidth of only a few hundred kHz. Energy counters that software can read bring similar signals within reach of a program, which the chapter on [power leaks without a probe](/software-visible-power-channels) covers.

<Quiz id="q1" />

## A simulated card {#card}

To read a trace we need one, so this chapter builds a small device model in Python. It stands for a smart card doing RSA with a 256-bit modulus. Numbers are held as eight 32-bit words, and the card multiplies one pair of words per clock cycle.

- A **multiplication** $a \cdot b$ needs every product of a word of $a$ with a word of $b$: $8 \times 8 = 64$ word products, so 64 cycles. The model leaves out the reduction mod $N$, which costs a real card about as many products again and the same for both operations, so on a real card a squaring is closer to its multiplication in length than here.
- A **squaring** $a^2$ uses a dedicated routine. The products $a_i a_j$ and $a_j a_i$ are equal, so it computes the product of each pair of different words once, 28 products, and adds the 8 squares $a_i^2$: $28 + 8 = 8 \cdot 9 / 2 = 36$ word products and 36 cycles.
- Between two operations, the loop and call code runs for 8 cycles at a low level of 3 units.

In every cycle of an operation the card draws 10 units plus a quarter of a unit for each 1 bit in the two words being multiplied. A random 32-bit word has 16 one bits on average, so a typical cycle draws $10 + 0.25 \cdot 32 = 18$ units. The oscilloscope takes one sample per cycle and adds Gaussian noise with standard deviation $\sigma$, the same kind of [measurement noise](/power-measurement-setups#averaging) that averaging reduces.

```python id="spa-core"
import numpy as np

WORDS = 8
MUL = np.array([(i, j) for i in range(WORDS) for j in range(WORDS)]).T          # 64 word products
SQR = np.array([(i, j) for i in range(WORDS) for j in range(i, WORDS)]).T       # 36: each cross product once
GAP, GAP_LEVEL, LEVEL, DATA = 8, 3.0, 10.0, 0.25


def word_hw(x):
    """Hamming weight of each 32-bit word of x, least significant word first."""
    return np.array([bin((x >> (32 * w)) & 0xFFFFFFFF).count("1") for w in range(WORDS)])


def op_samples(kind, a, b):
    """Noise-free samples of one operation: S squares a, M multiplies a by b."""
    i, j = SQR if kind == "S" else MUL
    ha, hb = word_hw(a), word_hw(b)
    return LEVEL + DATA * (ha[i] + hb[j])


def trace(ops, sigma, rng):
    """One captured trace of a list of operations (kind, a, b), with gaps between them and noise sigma."""
    parts = [np.full(GAP, GAP_LEVEL)]
    for kind, a, b in ops:
        parts += [op_samples(kind, a, b), np.full(GAP, GAP_LEVEL)]
    t = np.concatenate(parts)
    return t + rng.normal(0, sigma, len(t))
```

The rest of the model, in the full program below, contains the exponentiation algorithms (each returns the result and the list of operations it performed), the three analysis steps of the next section and a toy RSA key generated from a fixed seed.

<details><summary>Full program</summary>

```python title="spa_model.py" id="spa-full"
"""A simulated smart card that exponentiates, and the steps of simple power analysis (numpy only).

The card works on 256-bit numbers held as eight 32-bit words. A modular multiplication takes one clock cycle per
word product, 64 in all; a squaring computes each cross product once, 36 cycles. Between two operations the loop and
call code runs for 8 cycles at a low level. In every cycle of an operation the card draws 10 units plus a quarter
unit per 1 bit in the two words it multiplies. The oscilloscope takes one sample per cycle and adds Gaussian noise.
"""
import numpy as np

WORDS = 8
MUL = np.array([(i, j) for i in range(WORDS) for j in range(WORDS)]).T          # 64 word products
SQR = np.array([(i, j) for i in range(WORDS) for j in range(i, WORDS)]).T       # 36: each cross product once
GAP, GAP_LEVEL, LEVEL, DATA = 8, 3.0, 10.0, 0.25


def word_hw(x):
    """Hamming weight of each 32-bit word of x, least significant word first."""
    return np.array([bin((x >> (32 * w)) & 0xFFFFFFFF).count("1") for w in range(WORDS)])


def op_samples(kind, a, b):
    """Noise-free samples of one operation: S squares a, M multiplies a by b."""
    i, j = SQR if kind == "S" else MUL
    ha, hb = word_hw(a), word_hw(b)
    return LEVEL + DATA * (ha[i] + hb[j])


def trace(ops, sigma, rng):
    """One captured trace of a list of operations (kind, a, b), with gaps between them and noise sigma."""
    parts = [np.full(GAP, GAP_LEVEL)]
    for kind, a, b in ops:
        parts += [op_samples(kind, a, b), np.full(GAP, GAP_LEVEL)]
    t = np.concatenate(parts)
    return t + rng.normal(0, sigma, len(t))


def square_multiply(m, d, n):
    """Left-to-right square-and-multiply from r = m: an S for every bit after the leading 1, an M for each 1 bit."""
    r, ops = m, []
    for bit in bin(d)[3:]:
        ops.append(("S", r, r))
        r = r * r % n
        if bit == "1":
            ops.append(("M", r, m))
            r = r * m % n
    return r, ops


def multiply_always(m, d, n):
    """Square-and-multiply-always: the multiplication runs for every bit; for a 0 bit its result is thrown away."""
    r, ops = m, []
    for bit in bin(d)[3:]:
        ops.append(("S", r, r))
        r = r * r % n
        ops.append(("M", r, m))
        t = r * m % n
        r = t if bit == "1" else r
    return r, ops


def atomic(m, d, n):
    """Square-and-multiply in which a squaring calls the general multiplication routine (side-channel atomicity)."""
    r, ops = m, []
    for bit in bin(d)[3:]:
        ops.append(("M", r, r))
        r = r * r % n
        if bit == "1":
            ops.append(("M", r, m))
            r = r * m % n
    return r, ops


def ladder(m, d, n):
    """Montgomery ladder: R0 = m^j, R1 = m^(j+1); one M and one S for every bit after the leading 1."""
    r0, r1, ops = m, m * m % n, [("S", m, m)]
    for bit in bin(d)[3:]:
        if bit == "1":
            ops += [("M", r0, r1), ("S", r1, r1)]
            r0, r1 = r0 * r1 % n, r1 * r1 % n
        else:
            ops += [("M", r0, r1), ("S", r0, r0)]
            r0, r1 = r0 * r0 % n, r0 * r1 % n
    return r0, ops


def segment(t, k=5, min_len=12):
    """Operations found in a trace: runs where the k-point moving average lies above the midpoint between the gap
    level and the operation level, as (start, length); runs shorter than min_len samples are noise and dropped."""
    above = np.convolve(t, np.ones(k) / k, mode="same") > (GAP_LEVEL + LEVEL) / 2
    edges = np.flatnonzero(np.diff(np.concatenate(([0], above.astype(int), [0]))))
    runs = [(int(a), int(b - a)) for a, b in zip(edges[::2], edges[1::2])]
    return [r for r in runs if r[1] >= min_len]


def classify(runs):
    """Label each run S or M by its length: shorter than halfway between 36 and 64 cycles is a squaring."""
    cut = (SQR.shape[1] + MUL.shape[1]) / 2
    return "".join("S" if length < cut else "M" for _, length in runs)


def read_bits(kinds):
    """Square-and-multiply read back: the leading 1, then S M gives a 1 bit and a lone S a 0 bit."""
    bits, i = "1", 0
    while i < len(kinds):
        if kinds[i] == "S" and i + 1 < len(kinds) and kinds[i + 1] == "M":
            bits, i = bits + "1", i + 2
        else:
            bits, i = bits + "0", i + 1
    return bits


def block_means(t, runs):
    """Mean of the samples of each run: the data-dependent level of each operation."""
    return np.array([t[a:a + n].mean() for a, n in runs])


def is_prime(n):
    """Miller-Rabin with the first 20 primes as bases."""
    small = [2, 3, 5, 7, 11, 13, 17, 19, 23, 29, 31, 37, 41, 43, 47, 53, 59, 61, 67, 71]
    if n < 2 or any(n % p == 0 for p in small):
        return n in small
    s, q = 0, n - 1
    while q % 2 == 0:
        s, q = s + 1, q // 2
    for a in small:
        x = pow(a, q, n)
        if x in (1, n - 1):
            continue
        for _ in range(s - 1):
            x = x * x % n
            if x == n - 1:
                break
        else:
            return False
    return True


def toy_rsa(seed=2026):
    """A 256-bit RSA key from two 128-bit primes found from a fixed seed: (n, e, d)."""
    rng = np.random.default_rng(seed)
    primes = []
    while len(primes) < 2:
        c = int.from_bytes(rng.bytes(16), "big") | (3 << 126) | 1     # top two bits set, odd
        while not is_prime(c):
            c += 2
        primes.append(c)
    p, q = primes
    e = 65537
    d = pow(e, -1, (p - 1) * (q - 1))
    return p * q, e, d
```

</details>

Figure 1 shows the two operations without noise. Both draw about the same current; what tells them apart is their length.

![A noise-free simulated trace, one sample per clock cycle. After 8 cycles of loop code at a low level comes a squaring that lasts 36 cycles, then 8 more cycles of loop code, then a multiplication that lasts 64 cycles. Both operations draw about 18 units, with small variations that depend on the bits of the words being multiplied.](figures/shapes.svg)

*Figure 1. A squaring and a multiplication in the simulated card. Their levels are alike and their lengths differ.*

## Reading square-and-multiply from one trace {#reading}

Left-to-right [square-and-multiply](/public-key-operations-in-hardware#square-and-multiply) computes $m^d \bmod N$ by reading $d$ from its most significant bit. It starts with $r = m$, which uses up the leading 1 bit, and then for every further bit squares $r$, and multiplies $r$ by $m$ only if the bit is 1. For $d = 11 = 1011_2$ the card performs S for the 0 bit, then S M and S M for the two 1 bits: the sequence S S M S M.

Reading the trace back takes three steps.

1. **Find the operations.** Smooth the trace with a moving average over 5 samples and keep every stretch where it lies above the midpoint between the idle level, 3, and the base level of an operation, 10, which is 6.5. Stretches shorter than 12 samples are noise spikes and are dropped.
2. **Label each one.** A stretch shorter than the midpoint of 36 and 64, which is 50 samples, is a squaring; a longer one is a multiplication.
3. **Read the bits.** Write the leading 1. Then an S followed by an M is a 1 bit, and an S followed by another S, or by nothing, is a 0 bit.

The program runs the three steps on one trace each of the exponent 1011, of the private exponent 2753 from the toy RSA key of the [previous chapter](/public-key-operations-in-hardware#rsa-toy), and of a 256-bit private exponent.

```python title="read_trace.py"
import numpy as np
from spa_model import square_multiply, trace, segment, classify, read_bits, toy_rsa

rng = np.random.default_rng(108)                  # fixed seed: the same traces on every run
n, e, d = toy_rsa()                               # a 256-bit toy RSA key, private exponent d
SIGMA = 1.0                                       # noise of the simulated oscilloscope
print(f"seed 108, sigma {SIGMA}, modulus of {n.bit_length()} bits")
kept = []                                         # the traces, for the figures
for secret in (0b1011, 2753, d):
    m = int.from_bytes(rng.bytes(32), "big") % n  # a random input
    _, ops = square_multiply(m, secret, n)
    t = trace(ops, SIGMA, rng)                    # a single captured trace
    runs = segment(t)                             # step 1: find the operations
    kinds = classify(runs)                        # step 2: label each one S or M by its length
    bits = read_bits(kinds)                       # step 3: S M is a 1 bit, a lone S a 0 bit
    kept.append((t, runs, kinds))
    more = " ..." if len(runs) > 8 else ""
    print(f"{secret.bit_length()}-bit exponent: {len(t)} samples, {len(runs)} operations found")
    print("  lengths:", " ".join(str(length) for _, length in runs[:8]) + more)
    print("  labels: ", " ".join(kinds[:8]) + more)
    print(f"  read {bits[:12]}{'...' if len(bits) > 12 else ''}, equal to the exponent: {int(bits, 2) == secret}")
```

```text id="read-out" output-of="read_trace"
seed 108, sigma 1.0, modulus of 256 bits
4-bit exponent: 284 samples, 5 operations found
  lengths: 39 39 66 39 66
  labels:  S S M S M
  read 1011, equal to the exponent: True
12-bit exponent: 780 samples, 15 operations found
  lengths: 39 38 66 38 38 66 39 66 ...
  labels:  S S M S S M S M ...
  read 101011000001, equal to the exponent: True
256-bit exponent: 21812 samples, 402 operations found
  lengths: 39 66 39 38 66 39 38 66 ...
  labels:  S M S S M S S M ...
  read 110101110010..., equal to the exponent: True
```

All three exponents are read exactly, the 256-bit one from 402 operations in a single trace. The measured lengths come out two or three samples longer than the true 36 and 64 because the moving average smears each edge, and the cut at 50 sits far from both. The count also checks itself: an $n$-bit exponent read this way gives $n - 1$ squarings and $\mathrm{HW}(d) - 1$ multiplications, so the 402 operations of the 256-bit key are 255 squarings and 147 multiplications, and the key has 148 one bits. Figure 2 shows the first trace with its operations marked.

![One noisy simulated trace of 284 samples. Five operations stand out above the low loop code. Their lengths, 39, 39, 66, 39 and 66 samples, label them S, S, M, S, M. Under the trace, brackets group a lone S as a 0 bit and S followed by M as a 1 bit; after the leading 1 the trace reads 1011.](figures/segmented.svg)

*Figure 2. Reading the exponent 1011 from one trace: find the operations, label them by length, group them into bits.*

> [!DEFINITION] Simple power analysis
> An attack that recovers secret information by interpreting one power trace, or a few, directly, usually by identifying the sequence of operations a device performs. It needs no statistical model of the leakage and works whenever the sequence, or the time or code between operations, depends on the secret.

A worked problem fixes the reading rule. A trace of left-to-right square-and-multiply, starting from $r = m$, shows the operations S M S S M S S M. What is the exponent?

> [!SOLUTION] Show solution
> 1. Write the leading 1, which the algorithm uses up by starting from $r = m$.
> 2. Group the sequence: S M, S, S M, S, S M. Each S M is a 1 bit and each lone S is a 0 bit, giving 1, 0, 1, 0, 1.
> 3. The exponent is $110101_2$:
> $$
> d = 32 + 16 + 4 + 1 = 53.
> $$
> 4. Check by counting: a 6-bit exponent needs 5 squarings, and $\mathrm{HW}(53) = 4$ needs 3 multiplications, which matches the 5 S and 3 M in the sequence.

<Quiz id="q2" />

## Noise and averaging {#noise}

The traces above have noise $\sigma = 1$ against a gap of at least 7 units between the base level of an operation and the loop code, so the operations stand out. A real measurement may be noisier, and the attack has to find every one of several hundred operations without a mistake: a single missed or merged operation shifts every bit after it.

The program below captures traces of the 256-bit key at increasing noise and counts, out of 20 attempts, how often the whole exponent is read exactly. Each capture uses a fresh random input, as a card decrypting different messages would. The second column averages 16 such traces before reading.

<details><summary>Full program</summary>

```python title="noise.py"
import numpy as np
from spa_model import square_multiply, trace, segment, classify, read_bits, toy_rsa

rng = np.random.default_rng(31)                   # fixed seed
n, e, d = toy_rsa()
TRIALS, AVG = 20, 16                              # attempts per noise level; traces averaged per attempt

def capture(sigma):
    m = int.from_bytes(rng.bytes(32), "big") % n  # a fresh random input for every capture
    return trace(square_multiply(m, d, n)[1], sigma, rng)

def read(t):
    return int(read_bits(classify(segment(t))), 2) == d

print(f"seed 31, {TRIALS} attempts per noise level, averages of {AVG} traces")
print("sigma  one trace  average of 16")
for sigma in (1, 2, 3, 4, 6, 8, 12, 16):
    single = sum(read(capture(sigma)) for _ in range(TRIALS))
    avg = sum(read(np.mean([capture(sigma) for _ in range(AVG)], axis=0)) for _ in range(TRIALS))
    print(f"{sigma:5d}  {single:6d}/{TRIALS}  {avg:10d}/{TRIALS}")
```

</details>

```text id="noise-out" output-of="noise"
seed 31, 20 attempts per noise level, averages of 16 traces
sigma  one trace  average of 16
    1      20/20          20/20
    2      20/20          20/20
    3      16/20          20/20
    4      13/20          20/20
    6       0/20          20/20
    8       0/20          20/20
   12       0/20          20/20
   16       0/20           7/20
```

With one trace, the attack always succeeds at $\sigma = 2$, fails sometimes at 3 and 4, and never succeeds from 6 on. Averaging 16 traces divides the noise's standard deviation by $\sqrt{16} = 4$, so the averaged reading at $\sigma = 12$ faces about the noise of a single trace at $\sigma = 3$, and at $\sigma = 16$ that of a single trace at $\sigma = 4$. With only 20 attempts per row, the counts at matching noise differ by chance. Figure 3 plots both columns.

![Exact reads of the 256-bit exponent out of 20 attempts against the noise standard deviation. With one trace the count stays at 20 up to noise 2, falls to 16 and 13 at noise 3 and 4, and is 0 from noise 6 on. With averages of 16 traces it stays at 20 up to noise 12 and falls to 7 at noise 16.](figures/noise.svg)

*Figure 3. Averaging 16 traces lets the same reading work at much higher noise, as long as every trace has the same sequence.*

The averaging works even though every trace has a different input, because the attacker only needs the operations to line up in time, and they do: the exponent fixes the sequence and the model has no jitter. The data-dependent part of each operation averages out, while the shapes, which are what the reading uses, stay. The defences use this. A device that changes the sequence on every run, for example by [exponent blinding](/timing-attacks-on-software#defences), leaves the attacker one trace per sequence, and so caps the noise she can work against.

<Quiz id="q3" />

## When the operations look alike {#alike}

Our card makes the job easy because a squaring is much shorter than a multiplication. Many implementations use the same routine for both. Kocher, Jaffe and Jun named three ways the exponent can still leak: the two operations may draw different power, take different times, or be separated by different code. Even with one routine, the code that decides whether to multiply is a branch, and the branch taken runs instructions that the branch not taken does not.

The operands give the operations away too. A multiplication in square-and-multiply always multiplies by the same number $m$, while a squaring works on a fresh value each time. Where the multiplier's power follows its operands, as Kocher's list says it does, the multiplications in one trace resemble each other more than the squarings do. Walter turned this into an attack on a single trace in 2001 (CHES), and the box below describes it.

Finally, the total length of the trace is the number of operations, and for square-and-multiply that is $n - 1 + \mathrm{HW}(d) - 1$. One trace therefore always reveals the Hamming weight of the exponent unless the algorithm performs the same number of operations for every key.

> [!DEEPER] Going deeper
> **Horizontal attacks.** A 2048-bit modular multiplication on a 32-bit multiplier is about $64^2 = 4096$ word products, so a single operation is itself a long trace. Walter's "Big Mac" attack (CHES 2001) compares the word-level leakage of each long multiplication inside one exponentiation with a template of a multiplication by $m$, and decides operation by operation whether $m$ was an operand. In 2010, Clavier, Feix, Gagnerot, Roussellet and Verneuil (ICICS) used correlation across the word products of one operation to recover a whole exponent from one trace. Both are called horizontal, because they gather their statistics across one trace instead of down many traces, and both get easier with longer keys, since a longer modulus gives more word products per operation. They defeat defences that work by changing the exponent between runs, because they never combine two runs. Message blinding, described in the [section on blinding](#blinding), stops the correlation attack, which needs to know the input, but not Big Mac, which only needs to see that two multiplications share an operand, and works with an unknown or blinded input. Against both, implementations randomise the order of the word products, blind the operand afresh inside the exponentiation, or use an algorithm such as the ladder whose multiplications share no fixed operand.

## Regular algorithms {#regular}

The defence that SPA asks for is simple to state: the sequence of operations must be the same for every key. An algorithm with this property is called **regular**. Kocher, Jaffe and Jun gave the rule in 1999: avoid procedures that use secrets or secret-dependent intermediates for conditional branching. They added that for algorithms built on branches this can take creative coding and a serious loss of speed. For exponentiation there are three standard ways.

**Square-and-multiply-always.** Perform the multiplication for every bit, and keep its result only when the bit is 1. Coron proposed the elliptic-curve version, double-and-add-always, in 1999 (CHES). Every bit now costs one S and one M, so the sequence is S M S M ... whatever the key.

**The Montgomery ladder.** Keep two registers with $R_0 = m^j$ and $R_1 = m^{j+1}$. For each bit, one multiplication $R_0 R_1$ and one squaring update both, and the bit only decides which register receives which result. The [previous chapter](/public-key-operations-in-hardware#ladder) derives it; Joye and Yen showed in 2002 (CHES) that it resists SPA and uses no dummy operations, since every result is used.

**Side-channel atomicity.** Chevallier-Mames, Ciet and Joye proposed in 2004 (IEEE Transactions on Computers) to write every step as the same block of instructions, so that the trace is a row of identical blocks. Applied to square-and-multiply, the squaring calls the general multiplication routine with both operands equal to $r$. No dummy operation is added, so the number of blocks is that of plain square-and-multiply.

The program below runs each algorithm on two 256-bit keys, labels the operations in one trace of each with the reading steps of the previous section, and compares the two sequences.

<details><summary>Full program</summary>

```python title="regular.py"
import numpy as np
from spa_model import square_multiply, atomic, multiply_always, ladder, trace, segment, classify, toy_rsa

rng = np.random.default_rng(5)                    # fixed seed
n, e, d = toy_rsa()
d2 = int.from_bytes(rng.bytes(32), "big") | (1 << 255) | 1   # a second 256-bit exponent
print(f"seed 5, one bits: key A {bin(d).count('1')}, key B {bin(d2).count('1')} of 256")
for name, alg in (("square-and-multiply", square_multiply), ("atomic blocks", atomic),
                  ("multiply-always", multiply_always), ("Montgomery ladder", ladder)):
    seen = []
    for key in (d, d2):
        m = int.from_bytes(rng.bytes(32), "big") % n
        r, ops = alg(m, key, n)
        assert r == pow(m, key, n)                # every variant computes the same power
        t = trace(ops, 1.0, rng)
        seen.append((classify(segment(t)), len(t)))
    (ka, la), (kb, lb) = seen
    print(f"{name}:\n  A {ka.count('S')} S + {ka.count('M')} M in {la} cycles, "
          f"B {kb.count('S')} S + {kb.count('M')} M in {lb} cycles, same sequence: {ka == kb}")
```

</details>

```text id="regular-out" output-of="regular"
seed 5, one bits: key A 148, key B 126 of 256
square-and-multiply:
  A 255 S + 147 M in 21812 cycles, B 255 S + 125 M in 20228 cycles, same sequence: False
atomic blocks:
  A 0 S + 402 M in 28952 cycles, B 0 S + 380 M in 27368 cycles, same sequence: False
multiply-always:
  A 255 S + 255 M in 29588 cycles, B 255 S + 255 M in 29588 cycles, same sequence: True
Montgomery ladder:
  A 256 S + 255 M in 29632 cycles, B 256 S + 255 M in 29632 cycles, same sequence: True
```

Square-and-multiply shows each key's own sequence. Atomic blocks defeat the reading by length, since every block is a multiplication, but the blocks are not truly alike: a squaring has two equal operands and every real multiplication shares the operand $m$, which lets the horizontal attacks of the box above, and Amiel, Feix, Tunstall, Whelan and Marnane (SAC 2008), tell them apart. The count also leaks: key A's trace has 402 blocks and key B's 380, the Hamming weights plus 254, so the count gives away the number of 1 bits. Multiply-always and the ladder produce the same sequence and the same length for both keys. Figure 4 shows the four algorithms on the exponent 1011.

![Four simulated traces of the same input and exponent 1011. Square-and-multiply shows S S M S M in 284 cycles, which spells the bits. Atomic blocks show five operations of the same length in 368 cycles, so the order is hidden but the count of five still depends on the number of 1 bits. Multiply-always shows S M three times in 356 cycles, and the Montgomery ladder an S followed by M S three times in 400 cycles; these two sequences are the same for every exponent of the same length.](figures/regular.svg)

*Figure 4. The exponent 1011 under four algorithms. Only the last two have a sequence that is the same for every key.*

**The cost.** For key A the regular algorithms take 29588 and 29632 cycles against 21812 for square-and-multiply, about 36% more. On average, a random key has half its bits set, so square-and-multiply pays for a multiplication at half the bits and the regular algorithms at all of them. Atomic blocks take 28952 cycles here, 33% more, because in our card a squaring through the multiplication routine costs 64 cycles instead of 36. On hardware where a squaring costs nearly as much as a multiplication, atomicity is almost free, which is the case its authors designed for; where squarings are much cheaper, its advantage over the ladder shrinks.

> [!DEEPER] Going deeper
> **Fixed windows.** The $k$-ary method processes the exponent $k$ bits at a time: $k$ squarings, then one multiplication by a precomputed power $m^w$ for the window's value $w$. If the code also multiplies when $w = 0$, by the stored value $m^0 = 1$, the sequence is regular and faster than the ladder, since there is one multiplication per $k$ bits. Two new leaks appear. The table lookup's address depends on $w$, which is a target for [cache attacks](/cache-attacks-on-public-key-code), and a multiplication by 1 has very different operand data from one by a random-looking $m^w$, so the table entry for zero is usually replaced or the lookup is done in constant time over the whole table. Sliding windows skip runs of zeros and are irregular by design. For elliptic curves, the same ideas give double-and-add-always, the ladder over points and regular signed-digit recodings.

<Quiz id="q4" />

## What a regular sequence still leaks {#data-leaks}

A regular algorithm hides the order of operations, but the data inside each operation still depends on the key, and an attacker who chooses the input can make that data easy to see. In 2005, Yen, Lien, Moon and Ha (Mycrypt) showed this with an input of order two, $m = N - 1$. Since $N - 1 \equiv -1 \pmod N$, every power of it is either $-1$ or $+1$, and a squaring always returns $+1$.

Trace multiply-always with $m = -1$ on the exponent 1011:

1. Start with $r = -1$.
2. Bit 0: square $(-1)^2 = 1$; multiply $1 \cdot (-1) = -1$ and discard it, so $r = 1$.
3. Bit 1: square $1^2 = 1$; multiply $1 \cdot (-1) = -1$ and keep it, so $r = -1$.
4. Bit 1: square $(-1)^2 = 1$; multiply and keep, so $r = -1 = (-1)^{11}$.

The squarings in steps 2, 3 and 4 square $-1$, then $1$, then $-1$. Now look at the numbers as words. The number 1 is a single 1 bit in the lowest word, so squaring it draws about 10 units per cycle, while $N - 1$ looks like a random number and its squaring draws well above that, as Figure 5 shows. A squaring is high exactly when the bit handled before it was 1. The multiplications always compute $1 \cdot (-1)$ and say nothing, but the squarings spell out the key, one bit behind. The last bit is never followed by a squaring, and for RSA it is always 1, because $d$ is odd.

The ladder falls to the same input, a little less directly. Its two registers always hold $-1$ and $+1$ in some order, and the register it squares holds $-1$ exactly when the current bit differs from the previous one. Yen, Ko, Moon and Ha (ICISC 2005) reached the same relation between adjacent bits by another route, the relative doubling attack. Starting from the leading 1, the relations give every bit.

The program sends $N - 1$ to both algorithms, measures the mean level of each squaring in one trace, and reads the key. It repeats each attack with message blinding, explained in the next section, turned on.

```python title="chosen.py"
import numpy as np
from spa_model import multiply_always, ladder, trace, segment, classify, block_means, toy_rsa, LEVEL, DATA

rng = np.random.default_rng(1)                    # fixed seed
n, e, d = toy_rsa()
bits, HIGH, seen = bin(d)[2:], LEVEL + DATA * 16, {}   # HIGH: halfway between squaring 1 and a typical number
print(f"seed 1, sigma 1.0, input N-1, {len(bits)}-bit exponent")
for name, alg in (("multiply-always", multiply_always), ("Montgomery ladder", ladder)):
    for blind in (False, True):
        r = int.from_bytes(rng.bytes(32), "big") % n
        m = (n - 1) * pow(r, e, n) % n if blind else n - 1   # blinding multiplies the input by r^e
        t = trace(alg(m, d, n)[1], 1.0, rng)
        runs = segment(t)
        squares = [run for run, k in zip(runs, classify(runs)) if k == "S"]
        seen[name, blind] = levels = block_means(t, squares)   # mean level of every squaring
        high = levels > HIGH                      # was the number squared N-1 (high) or 1 (low)?
        if alg is multiply_always:                # squaring i+1 shows bit i; RSA's d is odd
            read = "1" + "".join("1" if h else "0" for h in high[1:]) + "1"
        else:                                     # each squaring shows bit XOR previous bit
            read = "1"
            for h in high[1:]:
                read += str(int(read[-1]) ^ int(h))
        ok = sum(a == b for a, b in zip(read, bits))
        print(f"{name}, {'blinded' if blind else 'plain'}: {ok} of {len(bits)} bits right")
```

```text id="chosen-out" output-of="chosen"
seed 1, sigma 1.0, input N-1, 256-bit exponent
multiply-always, plain: 256 of 256 bits right
multiply-always, blinded: 148 of 256 bits right
Montgomery ladder, plain: 256 of 256 bits right
Montgomery ladder, blinded: 134 of 256 bits right
```

One trace of the chosen input breaks both regular algorithms completely. With blinding, the squared values are random and every squaring is high. The reading then returns a fixed pattern, and the counts of right bits, 148 and 134 out of 256, are what a guess would give. Figure 5 shows the first 20 squarings of the two multiply-always traces.

![Mean level of the first 20 squarings in one simulated multiply-always trace. Top, plain input N-1: each squaring is either high, about 16, when it squares N-1, or low, about 10, when it squares 1, and a squaring is high exactly when the exponent bit handled just before it is 1. The bits read are written under the bars. Bottom, the same input blinded: every squaring is high and the bars say nothing about the bits.](figures/chosen.svg)

*Figure 5. Multiply-always with the input N - 1. The squarings give the bits away until the input is blinded.*

Two further attacks complete the picture. Fouque and Valette's **doubling attack** (CHES 2003) needs two traces, one with input $m$ and one with $m^2$, and works on square-and-multiply and multiply-always, the left-to-right algorithms whose squarings carry the running exponent directly; the Montgomery ladder resists it, which is why Yen, Ko, Moon and Ha devised the relative doubling attack described above. The worked problem below shows how. The other is a fault attack: if a fault injected into one multiplication of multiply-always leaves the output correct, that multiplication was a dummy and the bit was 0. This is the [safe-error attack](/fault-attacks-on-rsa-and-ecc#safe-error), an idea Yen and Joye introduced in 2000 (IEEE Transactions on Computers) that Yen, Kim, Lim and Moon applied to the dummy multiplication in 2001 (ICISC), and it is the main reason to prefer the ladder, which has no dummy operations, over multiply-always.

The doubling attack on the exponent $d = 78 = 1001110_2$: the device runs left-to-right multiply-always once on $m$ and once on $m^2$. Which squarings of the two traces operate on the same number, and what does that reveal?

> [!SOLUTION] Show solution
> 1. Let $a_k$ be the exponent held in the register after the first $k$ bits; it is the number formed by those bits, so $a_{k} = 2a_{k-1} + d_k$. For $d = 1001110_2$, the values $a_1$ to $a_7$ are $1, 2, 4, 9, 19, 39, 78$.
> 2. On input $m$, the squaring of step $k+1$ squares $m^{a_k}$. On input $m^2$, the squaring of step $k$ squares $(m^2)^{a_{k-1}} = m^{2a_{k-1}}$, and $2a_{k-1}$ runs through $2, 4, 8, 18, 38, 78$.
> 3. The two squarings work on the same number exactly when
> $$
> a_k = 2a_{k-1}, \quad\text{that is, when } d_k = 0.
> $$
> 4. Compare squaring $k+1$ of the first trace with squaring $k$ of the second: they match at $a_k = 2, 4$ ($d_2 = d_3 = 0$) and differ at $9, 19, 39$ ($d_4 = d_5 = d_6 = 1$). Matching operations draw the same power, so the attacker sees the matches without knowing the values. Two traces give every bit but the last, which she finds by trying both values. The dummy multiplications do not help, because the attack only looks at squarings.

<Quiz id="q5" />

<Quiz id="q6" />

## Randomising the operands {#blinding}

The attacks of the previous section all control or predict the numbers inside the exponentiation. The answer is to randomise them, a technique the chapter on [timing attacks](/timing-attacks-on-software#defences) introduces for another reason.

- **Message blinding**, which the timing chapter calls base blinding, exponentiates $m' = m \cdot r^e \bmod N$ for a fresh random $r$ and multiplies the result by $r^{-1}$. The device never works on the attacker's $m$, so the input $N - 1$ becomes a random number, and the doubling attack's $m$ and $m^2$ become unrelated.
- **Exponent blinding** uses $d' = d + k \varphi(N)$ for a fresh random $k$, which gives the same result and a different bit pattern on every run. It defeats averaging across runs and any attack that compares two runs, and it hides the Hamming weight.

Neither replaces a regular algorithm. Blinding changes the data, but if the sequence still follows the exponent, one trace still shows $d'$, and $d'$ is as good as $d$ to an attacker, since $m^{d'} = m^d$ for every $m$. The defences work in layers: a regular algorithm hides the sequence, blinding hides the operands, and together they leave an attacker with one trace of random-looking data in a fixed pattern.

The size of the blinding factor matters. Coron's 1999 countermeasure used a 20-bit $k$. Fouque and Valette noted that the doubling attack then still works by the birthday paradox: with $2^{10}$ traces on $m$ and $2^{10}$ on $m^2$, there are $2^{20}$ pairs of runs, and among them one pair is likely to share the same $k$. Comparing every pair finds it, because only the right pair shows the many matching squarings that a shared exponent produces.

The cost of blinding is small next to that of the exponentiation: computing $r^e$ with $e = 65537$ takes 17 modular multiplications, and a $k$ of 64 bits lengthens a 2048-bit exponent by about 3%.

<Quiz id="q7" />

## Evaluating an SPA defence {#evaluation}

An SPA defence needs evidence that it works, and evaluators gather three kinds. The first is inspection: look at traces of different keys and inputs for any pattern that follows the key, as in Figure 4. The second is a set of chosen-input tests, including the special inputs above ($N - 1$, $m$ and $m^2$, small values) and faults where safe-error attacks are in scope. The third is a statistical test that leaves the judgement to arithmetic: capture many traces with key A and many with key B and test, at every sample, whether the two sets of traces differ. [Welch's $t$-test](/testing-for-timing-leaks-welch-and-dudect#welch) is the usual choice, with $|t| > 4.5$ as the line for a leak, the threshold of the testing methodology Goodwill, Jun, Jaffe and Rohatgi published in 2011, which the [leakage assessment chapter](/leakage-assessment-tvla#procedure) treats in full.

A trace of about 30000 samples brings a pitfall. Even with no leak at all, each sample has a chance of about 1 in 86000 of crossing 4.5 with 100 traces per key, a little more than the large-sample figure in the [section on many samples](/leakage-assessment-tvla#multiple) of the leakage assessment chapter, because $t$ from so few traces has heavier tails than the normal distribution. So one experiment over 30000 samples crosses somewhere about 3 times in 10, and over a million samples it almost always does. Goodwill and colleagues therefore require two independent experiments that both exceed the threshold, with the same sign, at the same sample. The program below runs that test on every algorithm, with 100 traces per key in each experiment, first with random inputs and then with the chosen input $N - 1$.

<details><summary>Full program</summary>

```python title="evaluate.py"
"""Fixed key against fixed key: do the traces of key A and key B differ anywhere? Welch's t at every sample,
in two independent experiments; a sample counts as a leak only where both exceed 4.5 with the same sign."""
import numpy as np
from spa_model import square_multiply, atomic, multiply_always, ladder, trace, toy_rsa, GAP_LEVEL

rng = np.random.default_rng(77)                   # fixed seed
n, e, d = toy_rsa()
d2 = int.from_bytes(rng.bytes(32), "big") | (1 << 255) | 1   # key B
N, SIGMA, WIDTH = 100, 1.0, 29700                 # traces per key, noise, samples kept per trace


def traces(alg, key, chosen, blind):
    out = np.full((N, WIDTH), GAP_LEVEL)          # shorter traces are padded with the idle level
    for i in range(N):
        m = n - 1 if chosen else int.from_bytes(rng.bytes(32), "big") % n
        if blind:                                 # message blinding: m * r^e for a fresh random r
            m = m * pow(int.from_bytes(rng.bytes(32), "big") % n, e, n) % n
        t = trace(alg(m, key, n)[1], SIGMA, rng)
        out[i, :len(t)] = t
    return out


def welch(a, b):
    va, vb = a.var(axis=0, ddof=1), b.var(axis=0, ddof=1)
    return (a.mean(0) - b.mean(0)) / np.sqrt(va / N + vb / N + 1e-12)


print(f"seed 77, {N} traces per key and experiment, sigma {SIGMA}, threshold 4.5")
print(f"one bits: key A {bin(d).count('1')}, key B {bin(d2).count('1')}")
print("algorithm            inputs         max |t|   max |t|   leaks")
for name, alg, chosen, blind in (("square-and-multiply", square_multiply, False, False),
                                 ("atomic blocks", atomic, False, False),
                                 ("multiply-always", multiply_always, False, False),
                                 ("Montgomery ladder", ladder, False, False),
                                 ("multiply-always", multiply_always, True, False),
                                 ("Montgomery ladder", ladder, True, False),
                                 ("Montgomery ladder", ladder, True, True)):
    t1, t2 = (welch(traces(alg, d, chosen, blind), traces(alg, d2, chosen, blind)) for _ in range(2))
    both = int(np.sum(((t1 > 4.5) & (t2 > 4.5)) | ((t1 < -4.5) & (t2 < -4.5))))
    inputs = ("N-1, blinded" if blind else "N-1") if chosen else "random"
    print(f"{name:<20} {inputs:<13} {abs(t1).max():8.1f}  {abs(t2).max():8.1f}  {both:6d}")
```

</details>

```text id="evaluate-out" output-of="evaluate"
seed 77, 100 traces per key and experiment, sigma 1.0, threshold 4.5
one bits: key A 148, key B 147
algorithm            inputs         max |t|   max |t|   leaks
square-and-multiply  random           131.3     124.4    4696
atomic blocks        random           121.6     124.3      64
multiply-always      random             4.3       4.6       0
Montgomery ladder    random             4.4       4.1       0
multiply-always      N-1               74.0      74.2    4860
Montgomery ladder    N-1               72.3      72.7    7368
Montgomery ladder    N-1, blinded       4.4       4.4       0
```

The columns give the largest $|t|$ in each experiment and the number of samples where both cross the threshold together. Square-and-multiply leaks at thousands of samples. Atomic blocks leak at exactly 64, the length of the one extra block that key A's extra 1 bit adds at the end of its trace. With random inputs, multiply-always and the ladder pass: their largest values are near 4.5, as chance predicts for this many samples, and one even crosses 4.5 in one experiment, but no sample crosses in both. With the input $N - 1$ the same two algorithms fail at thousands of samples, and the blinded ladder passes again. Figure 6 compares the largest values.

![Horizontal bars on a logarithmic axis, one per setting, giving the largest |t| over all samples in the first of two experiments with 100 traces per key, with short dashed marks at the threshold 4.5. Square-and-multiply with random inputs: 131.3; atomic blocks with random inputs: 121.6; multiply-always with random inputs: 4.3; Montgomery ladder with random inputs: 4.4; multiply-always with N-1: 74.0; Montgomery ladder with N-1: 72.3; Montgomery ladder with N-1, blinded: 4.4.](figures/evaluation.svg)

*Figure 6. The fixed-key test separates the defences, but only when it includes the chosen input.*

The lesson for evaluation is in the middle rows. A test with random inputs passes multiply-always and the ladder, and both fall to one trace of a chosen input. A statistical test can only find the leaks that its inputs provoke, so evaluation methodologies combine it with a list of known attacks and the special inputs those attacks use. And a pass says nothing about leakage that needs many traces to see: a regular, blinded exponentiation still processes key-dependent data, which is what [differential power analysis](/differential-power-analysis#selection), the next chapter, goes after.

<Quiz id="q8" />

## A last exercise {#exercise}

A device runs the Montgomery ladder without blinding. You send it $m = N - 1$ and measure one trace. Ignoring the first squaring, which squares $m$ itself, the next five squarings are high, low, high, high, high. The exponent has 6 bits. What is it?

> [!SOLUTION] Show solution
> 1. In the ladder with input $-1$, a squaring is high (it squares $-1$) exactly when the current bit differs from the previous bit.
> 2. The leading bit is 1. The five squarings give, in order, "differs", "same", "differs", "differs", "differs".
> 3. Apply them one at a time: $1 \to 0 \to 0 \to 1 \to 0 \to 1$.
> 4. The exponent is $100101_2 = 32 + 4 + 1 = 37$.
> 5. Check: 37 is odd, as an RSA private exponent must be.

## Sources {#sources}

- Kocher, Jaffe and Jun, "Differential Power Analysis", CRYPTO 1999.
- Mangard, Oswald and Popp, *Power Analysis Attacks: Revealing the Secrets of Smart Cards*, Springer, 2007.
- Coron, "Resistance Against Differential Power Analysis for Elliptic Curve Cryptosystems", CHES 1999.
- Walter, "Sliding Windows Succumbs to Big Mac Attack", CHES 2001.
- Joye and Yen, "The Montgomery Powering Ladder", CHES 2002.
- Fouque and Valette, "The Doubling Attack: Why Upwards Is Better than Downwards", CHES 2003.
- Chevallier-Mames, Ciet and Joye, "Low-Cost Solutions for Preventing Simple Side-Channel Analysis: Side-Channel Atomicity", IEEE Transactions on Computers, 2004.
- Yen, Lien, Moon and Ha, "Power Analysis by Exploiting Chosen Message and Internal Collisions", Mycrypt 2005.
- Yen, Ko, Moon and Ha, "Relative Doubling Attack Against Montgomery Ladder", ICISC 2005.
- Amiel, Feix, Tunstall, Whelan and Marnane, "Distinguishing Multiplications from Squaring Operations", SAC 2008.
- Yen and Joye, "Checking Before Output May Not Be Enough Against Fault-Based Cryptanalysis", IEEE Transactions on Computers, 2000.
- Yen, Kim, Lim and Moon, "A Countermeasure against One Physical Cryptanalysis May Benefit Another Attack", ICISC 2001.
- Clavier, Feix, Gagnerot, Roussellet and Verneuil, "Horizontal Correlation Analysis on Exponentiation", ICICS 2010.
- Goodwill, Jun, Jaffe and Rohatgi, "A Testing Methodology for Side-Channel Resistance Validation", NIST Non-Invasive Attack Testing Workshop, 2011.
