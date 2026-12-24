---
title: "Timing Attacks on Software: Early Exits, Square-and-Multiply and Kocher's 1996 Attack"
slug: "timing-attacks-on-software"
date: "2026-12-24"
updated: "2026-12-24"
description: "How the running time of ordinary code gives secrets away: an early-exit PIN check, Kocher's variance attack on modular exponentiation, Schindler's observation about RSA with the Chinese remainder theorem, why the attacks work across a network, and what blinding, constant-time code and other defences cost. Every timing is simulated from a stated model."
tags: [hardware-security, side-channels, timing-attacks, rsa, montgomery-multiplication, blinding, remote-timing, kocher]
series: "hardware-security"
series_order: 72
teaches: [hws-early-exit-comparison-leak, hws-kocher-timing-attack, hws-remote-timing-feasibility, hws-timing-variance-analysis]
mentions: [hws-square-and-multiply, hws-montgomery-multiplication]
prerequisites: [side-channel-fundamentals, public-key-operations-in-hardware]
merged_from: []
---

A timing attack needs neither physical access nor hardware state shared with the victim. The attacker sends inputs, waits for the answers and writes down how long each one took. If the time depends on a secret, enough of those numbers give the secret away. Paul Kocher showed in 1996 (CRYPTO) that this works against the private-key operations of RSA and Diffie-Hellman, and seven years later Brumley and Boneh did it to a web server across a campus network.

This chapter starts with the simplest leak, a comparison that stops at the first wrong digit, and then follows Kocher's statistical attack on modular exponentiation step by step. Then it turns to Schindler's attack on RSA with the Chinese remainder theorem, the reasons network noise fails to stop any of them, and the defences with their costs. All timings come from simulations whose models are stated next to them; the published results are quoted from the papers.

**Prerequisites:** [side-channel fundamentals](/side-channel-fundamentals) for the signal-and-noise view of a leak, and [public-key operations](/public-key-operations-in-hardware) for [square-and-multiply](/public-key-operations-in-hardware#square-and-multiply), [CRT decryption](/public-key-operations-in-hardware#crt) and [Montgomery multiplication](/public-key-operations-in-hardware#montgomery) with its [final subtraction](/public-key-operations-in-hardware#final-subtraction).

## What a timing attacker has {#model}

The victim is a program that holds a secret $k$ and answers requests: a device that checks a PIN, a server that decrypts with an RSA key, a library that verifies a message authentication tag. The attacker can send inputs of her choice, or at least see the inputs others send, and can measure the time from request to answer. She knows the code, or can work it out, because the algorithm is public and the implementation usually is too. She cannot read memory, attach instruments or run code on the victim's machine.

Each measurement is a number

$$
T = f(k, x) + e,
$$

where $x$ is the input, $f$ is the time the code takes for this secret and this input, and $e$ is noise from the measurement, the operating system and the network. The attack works whenever $f$ depends on $k$ in a way the attacker can model, because $e$ does not depend on $k$ and averages away. [Time as a signal](/timing-as-a-signal-and-cycle-counters#root) lists where secret-dependent time comes from. Two shapes of $f$ cover this chapter. In the first, the secret decides how much work is done, so the time reveals it directly. In the second, the time of every step depends on data the attacker can compute for a guessed piece of the key, and statistics tell the right guess from the wrong ones.

## Early exits {#early-exit}

The natural way to compare a guess with a secret is to walk through both and return at the first difference. That is what a hand-written PIN loop does, and what `memcmp` and `strcmp` do in most libraries. The work done, and so the time, grows with the number of leading characters that match.

[Time as a signal](/timing-as-a-signal-and-cycle-counters#pin) measured such a check for the PIN 2705 on a simulated PicoRV32 core: 41 cycles when the first digit is wrong, 56 and 71 cycles with one and two correct leading digits, and 79 with three, where the compiled code had turned the last comparison into a branch-free subtraction. An attacker who sees those exact numbers finds the PIN digit by digit. She times 0000 to 9000 and keeps the slowest, which is the right first digit; then she fixes it and repeats for the second and third. The fourth digit needs no timing, because the device answers accept or reject.

**How many guesses.** Guessing blindly needs up to $10^4 = 10000$ tries, and $(10^4 + 1)/2 = 5000.5$ on average, because the PIN is equally likely to be any of them. With the leak, each of the first three digits takes exactly 10 timed guesses and the last takes at most 10, so

$$
3 \times 10 + 10 = 40
$$

guesses in the worst case. If the attacker stops at the accepted last digit, that digit takes $5.5$ tries on average and the whole attack $30 + 5.5 = 35.5$. For an $n$-digit secret the leak turns $10^n$ into about $10n$: an exponential search becomes a linear one.

**With noise.** Real measurements are not that clean. Interrupts, frequency changes and other programs add noise much larger than 15 cycles, and the attacker answers with [repetition](/timing-as-a-signal-and-cycle-counters#noise): time each guess $R$ times and compare the averages. The noise of an average of $R$ independent timings with standard deviation $\sigma$ is $\sigma/\sqrt{R}$, so the 15-cycle step becomes visible once $\sigma/\sqrt{R}$ is well below it. The program simulates the same check, idealised to a step of 15 cycles for each of the first three digits, with Gaussian noise of $\sigma = 40$ cycles and runs the attack 1000 times for each $R$. A guess that does not fill all four places is padded with dashes, which match no digit.

```python title="pin_attack.py"
# pin_attack.py: the digit-by-digit attack on a simulated early-exit PIN check.
import random
SECRET, BASE, STEP, NOISE = "2705", 41, 15, 40   # cycles: base, per right digit, noise sigma

def check(guess, rng):                 # (accepted?, measured cycles)
    right = 0
    while right < 4 and guess[right] == SECRET[right]:
        right += 1                     # the loop leaves at the first wrong digit
    return right == 4, BASE + STEP * right + rng.gauss(0, NOISE)

def attack(reps, rng):                 # (PIN found?, number of checks)
    known = ""
    for pos in range(3):               # digits 1-3: slowest average wins; '-' pads
        avg = {d: sum(check((known + d).ljust(4, "-"), rng)[1] for _ in range(reps))
               for d in "0123456789"}
        known += max(avg, key=avg.get)
    for n, d in enumerate("0123456789", 1):        # digit 4: the answer tells
        if check(known + d, rng)[0]:
            return True, 30 * reps + n
    return False, 30 * reps + 10
rng = random.Random(2026)              # fixed seed: the same output every run
for reps in (1, 16, 64, 256):
    runs = [attack(reps, rng) for _ in range(1000)]
    print(f"R = {reps:3}: PIN found in {sum(r[0] for r in runs) / 10:5.1f}%"
          f" of 1000 attacks, {sum(r[1] for r in runs) / 1000:4.0f} checks per attack")
```

```text id="pin-out"
R =   1: PIN found in   0.2% of 1000 attacks,   40 checks per attack
R =  16: PIN found in  13.0% of 1000 attacks,  489 checks per attack
R =  64: PIN found in  72.2% of 1000 attacks, 1927 checks per attack
R = 256: PIN found in  99.9% of 1000 attacks, 7686 checks per attack
```

With one timing per guess the attack almost never works. Figure 1 shows why: the ten averages for the first digit scatter over about 100 cycles and the right digit is lost among them. Two single readings even fall below zero: the Gaussian noise model has no floor, which a real timer has, and that simplification does not affect the averages the attack uses. With 64 timings the noise of each average falls to $40/\sqrt{64} = 5$ cycles, and the right digit stands out.

![Two dot plots of the average simulated time of the guesses 0--- to 9--- against the PIN 2705, with noise of standard deviation 40 cycles. Left, one timing per guess: the ten values scatter between about -23 and 76 cycles and the right digit 2 is the lowest of all. Right, 64 timings per guess: the nine wrong digits sit between 36 and 48 cycles and the right digit stands out at 55.](figures/pin-means.svg)

*Figure 1. Average time of each first-digit guess, with the right digit, 2, in red. Averaging 64 timings shrinks the noise until the extra 15 cycles of the right digit show.*

The success rate follows from the model. The right digit's average is normal with mean 15 cycles above the others and the same standard deviation $\sigma/\sqrt{R}$, so it is the largest of the ten with probability

$$
P_1 = \int_{-\infty}^{\infty} \varphi(z)\, \Phi\!\left(z + \frac{15\sqrt{R}}{\sigma}\right)^{9} dz,
$$

where $\varphi$ and $\Phi$ are the standard normal density and distribution function. Three digits must all be found, so the attack succeeds with probability $P_1^3$: 0.005, 0.132, 0.735 and 0.9997 for the four values of $R$, which the simulated 0.2%, 13.0%, 72.2% and 99.9% match within the scatter of 1000 runs.

Notice the last row. With this much noise, 7686 checks are needed, more than the 5000.5 that blind guessing needs on average. A 4-digit PIN is too short for the leak to pay; the same leak in a 16-byte authentication tag is fatal, as the next problem shows. A retry counter that locks the device after a few wrong PINs stops both attacks, because both need many guesses.

**Problem.** A server checks a 16-byte message authentication tag with an early-exit byte compare, and every byte's comparison leaks. An attacker who wants a valid tag for a forged message needs 100 timings to see one byte's step. How many requests does the attack need in the worst case, and how does that compare with guessing the tag?

> [!SOLUTION] Show solution
>
> 1. Each of the first 15 bytes has 256 candidates, and each candidate is timed 100 times:
>
>    $$
>    15 \times 256 \times 100 = 384000.
>    $$
>
> 2. The last byte needs no timing: the server accepts the right tag. That adds at most 256 requests, so the worst case is
>
>    $$
>    384000 + 256 = 384256 \text{ requests.}
>    $$
>
> 3. Guessing blindly needs up to $2^{128}$, about $3.4 \times 10^{38}$, requests. The timing attack is practical where the blind search is hopeless.

The fix is a compare that reads every byte and combines the differences before deciding, so its time depends only on the length. [Constant-time programming](/constant-time-programming#compare) builds it and explains why `memcmp` does not qualify.

<Quiz id="q1" />

<Quiz id="q2" />

## Time that depends on the key {#key-dependent}

RSA decryption and Diffie-Hellman both compute $y^d \bmod N$ with a secret exponent $d$. Kocher's paper uses the left-to-right loop below, which for each bit of $d$ from the top multiplies by $y$ when the bit is 1 and then squares. It is [square-and-multiply](/public-key-operations-in-hardware#square-and-multiply) with the squaring of the next step moved to the end of this one.

```text
s = 1
for each bit of d, from the most significant:
    r = s * y mod N      if the bit is 1, else r = s
    s = r * r mod N
return r
```

The total time grows with the number of 1 bits, so one measurement reveals roughly the Hamming weight of $d$. That alone is little information. Kocher's observation was that the time of each multiplication also varies with its operands, and that the attacker can compute those operands for a guessed beginning of the key. In a Montgomery implementation the variation comes from the [final subtraction](/public-key-operations-in-hardware#final-subtraction): a product that ends at or above $N$ costs one more subtraction. Schindler showed in 2000 (CHES) that this happens in a squaring with probability about $N/(3R)$ and in a multiplication by a fixed operand $\bar y$ with probability about $\bar y/(2R)$, where $R$ is the Montgomery radix (a different quantity from the repetition count $R$ of the PIN attack).

The chapter's toy victim decrypts with a 32-bit RSA modulus $N = 3422961481$, the product of the primes $p = 60013$ and $q = 57037$, and the private exponent $d = 1844733329$, which has 31 bits. These sizes are absurdly insecure and keep every run fast. Each Montgomery product with $R = 2^{32}$ costs 100 cycles plus 10 for the final subtraction when it happens, and each measured time adds Gaussian noise with $\sigma = 20$ cycles. Everything else in a decryption is taken to cost a fixed time.

<details><summary>Full program</summary>

The toy key, Montgomery multiplication and the timed loop:

```python title="toyrsa.py"
"""toyrsa.py: a toy RSA key, Montgomery multiplication and a timing model.
The sizes are far too small to be secure; they keep every run fast and every number checkable."""
P, Q = 60013, 57037                    # two primes below 2^16, Q < P
N = P * Q                              # 3422961481, a 32-bit modulus
E = 65537
D = pow(E, -1, (P - 1) * (Q - 1))      # 1844733329, a 31-bit private exponent
MUL, EXTRA = 100, 10                   # cycles per Montgomery product, extra cycles for the final subtraction


class Mont:
    """Montgomery arithmetic modulo n with R = 2^k."""
    def __init__(self, n, k):
        self.n, self.k, self.mask = n, k, (1 << k) - 1
        self.np = -pow(n, -1, 1 << k) & self.mask      # N' = -n^-1 mod R
        self.one = (1 << k) % n                        # 1 in Montgomery form
        self.r2 = (1 << (2 * k)) % n

    def mul(self, a, b):
        """REDC(a*b): the product a*b/R mod n and the cycles it took."""
        t = a * b
        t = (t + ((t & self.mask) * self.np & self.mask) * self.n) >> self.k
        if t >= self.n:
            return t - self.n, MUL + EXTRA             # the conditional final subtraction
        return t, MUL

    def to(self, x):
        return self.mul(x % self.n, self.r2)[0]        # x*R mod n

    def back(self, x):
        return self.mul(x, 1)[0]                       # x/R mod n


def timed_pow(m, ybar, bits):
    """Kocher's loop on a base already in Montgomery form: for each exponent bit,
    multiply if the bit is 1, then square. Returns (result in Montgomery form, cycles)."""
    s, cycles, r = m.one, 0, m.one
    for bit in bits:
        r = s
        if bit:
            r, c = m.mul(s, ybar)
            cycles += c
        s, c = m.mul(r, r)
        cycles += c
    return r, cycles
```

</details>

## Kocher's variance test {#kocher}

Write the measured time of one decryption as the sum of the times of its iterations,

$$
T = e + \sum_{i=0}^{w-1} t_i ,
$$

where $t_i$ is the time of iteration $i$, $w$ is the number of iterations and $e$ collects everything else: measurement noise, loop overhead and any part the attacker does not model. Suppose the attacker already knows the first $b$ bits of $d$. For every message $y$ she can then run the first $b$ iterations herself, with the victim's code and the victim's timing model, and compute $t_0, \dots, t_{b-1}$ exactly. Subtracting them leaves

$$
T - \sum_{i=0}^{b-1} t_i = e + \sum_{i=b}^{w-1} t_i .
$$

If the iteration times are independent of each other and of $e$, the variance of this residual over many messages is

$$
\mathrm{Var}(e) + (w - b)\,\mathrm{Var}(t).
$$

Each correctly emulated iteration removes one $\mathrm{Var}(t)$. Now suppose the guess is right only up to bit $c < b$. From iteration $c$ on, the attacker computes with wrong intermediate values, so her $t_i$ are unrelated to the victim's. Subtracting an unrelated term leaves the real one in place and adds the variance of the fake one, so each of those $b - c$ iterations adds $\mathrm{Var}(t)$ instead of removing it:

$$
\mathrm{Var}(e) + \bigl(w - b + 2(b - c)\bigr)\mathrm{Var}(t).
$$

> [!THEOREM] Kocher's variance test
> To find the next bit, emulate one more iteration under each of the two guesses and subtract. The guess that leaves the smaller residual variance over the measured messages is the right one, with an expected margin of $2\,\mathrm{Var}(t)$ for every wrongly emulated iteration.

**How many measurements.** Kocher modelled the iteration times as independent normal variables and assumed $\mathrm{Var}(e)$ small. With $j$ measured messages, the right guess then has the smaller variance with probability about

$$
\Phi\!\left(\sqrt{\frac{j\,(b-c)}{2\,(w-b)}}\right),
$$

so the number of measurements needed grows in proportion to the length of the exponent. He checked it on RSAREF, a reference library of the time, running on a 120-MHz Pentium. A 512-bit exponentiation with a 256-bit exponent processed two bits per iteration has 128 iterations and about 352 multiplications. With $j = 250$, $b = 1$, $c = 0$ and $w = 127$ the formula predicts

$$
\Phi\!\left(\sqrt{\tfrac{250}{252}}\right) \approx 0.84,
$$

and in his 2450 trials 2168 picked the right bit pair, a rate of 0.885.

**Error detection.** A wrong guess does not stay hidden. Once the attacker's intermediate values are wrong, every later emulated iteration is unrelated to the real one, both candidate guesses add variance, and the gap between them disappears. An attacker who sees that no guess helps any more knows she went wrong a few bits back and can return to the last clear decision. Kocher noted that keeping a short list of likely prefixes, instead of one, turns this into error correction and lowers the number of measurements.

**The toy attack.** One detail of Montgomery arithmetic needs care. Every multiplication in a decryption uses the same operand $\bar y$, so a message with a large $\bar y$ makes all of its multiplications more likely to need the final subtraction. Their times are correlated through $\bar y$, which breaks the independence the derivation assumes: subtracting a wrongly predicted multiplication still removes part of that common trend and can lower the variance. The squarings work on a value that changes at every step, so the attacker predicts only the squaring of each iteration and leaves the multiplications in $e$. The guess still decides which value is squared, so the test keeps its power.

```python id="kocher-attack"
def attack(ys, ts, nbits, force=None, trace=None):
    s = [m.one] * len(ys)              # each ciphertext's state after the known bits
    done = [0] * len(ys)               # predicted cycles of the known squarings
    yb = [m.to(y) for y in ys]
    bits = [1]                         # the leading bit is 1
    for b in range(nbits):             # b = index of the bit being guessed
        cand = {}
        for g in ((1,) if b == 0 else (0, 1)):
            r = [m.mul(s[i], yb[i])[0] if g else s[i] for i in range(len(ys))]
            sq = [m.mul(x, x) for x in r]          # the squaring that follows
            nd = [d + c for d, (_, c) in zip(done, sq)]
            v = pvariance([t - d for t, d in zip(ts, nd)])
            cand[g] = (v, [x for x, _ in sq], nd)
        g = min(cand, key=lambda k: cand[k][0])    # keep the smaller variance
        if force == b:
            g = 1 - g                  # a deliberate wrong guess, for the figure
        if trace is not None:
            trace.append({k: c[0] for k, c in cand.items()} | {"pick": g})
        if b:
            bits.append(g)
        _, s, done = cand[g]
    return bits
```

The code follows the derivation. For each ciphertext, `s[i]` is the state after the bits already decided and `done[i]` holds the predicted cycles of their squarings, so `t - d` is the residual $T - \sum t_i$. For each guess `g` the loop multiplies by $\bar y$ if `g` is 1, predicts the squaring that follows with the victim's timing model, and `pvariance` gives the residual variance. The guess with the smaller variance wins, and its states and cycle counts become the known part for the next bit. The arguments `force` and `trace` only serve Figure 2.

The program draws random ciphertexts, times the victim's exponentiation of each, and runs the attack ten times for each number of timings $j$. A last run attacks a victim that blinds its input, which the [defences](#defences) section explains.

```text id="kocher-out"
secret exponent: 31 bits; noise sigma 20 cycles
 1000 timings: exponent recovered in 2 of 10 attacks
 2000 timings: exponent recovered in 6 of 10 attacks
 4000 timings: exponent recovered in 10 of 10 attacks
blinded, 4000 timings: 15 of 30 unknown bits right
```

<details><summary>Full program</summary>

```python title="kocher.py"
# kocher.py: Kocher's variance attack on simulated timings of the toy RSA decryption.
import random
from statistics import pvariance
from toyrsa import N, E, D, Mont, timed_pow

m = Mont(N, 32)                        # Montgomery arithmetic with R = 2^32
BITS = [int(b) for b in bin(D)[2:]]    # the secret: 31 bits, the first one is 1
NOISE = 20                             # cycles of Gaussian measurement noise


def measure(j, rng, blind=False):
    """j random ciphertexts and the measured time of the victim's exponentiation of each."""
    ys, ts = [rng.randrange(2, N) for _ in range(j)], []
    for y in ys:
        if blind:                      # base blinding: the victim works on y * r^e
            y = y * pow(rng.randrange(2, N), E, N) % N
        ts.append(timed_pow(m, m.to(y), BITS)[1] + rng.gauss(0, NOISE))
    return ys, ts


def attack(ys, ts, nbits, force=None, trace=None):
    s = [m.one] * len(ys)              # each ciphertext's state after the known bits
    done = [0] * len(ys)               # predicted cycles of the known squarings
    yb = [m.to(y) for y in ys]
    bits = [1]                         # the leading bit is 1
    for b in range(nbits):             # b = index of the bit being guessed
        cand = {}
        for g in ((1,) if b == 0 else (0, 1)):
            r = [m.mul(s[i], yb[i])[0] if g else s[i] for i in range(len(ys))]
            sq = [m.mul(x, x) for x in r]          # the squaring that follows
            nd = [d + c for d, (_, c) in zip(done, sq)]
            v = pvariance([t - d for t, d in zip(ts, nd)])
            cand[g] = (v, [x for x, _ in sq], nd)
        g = min(cand, key=lambda k: cand[k][0])    # keep the smaller variance
        if force == b:
            g = 1 - g                  # a deliberate wrong guess, for the figure
        if trace is not None:
            trace.append({k: c[0] for k, c in cand.items()} | {"pick": g})
        if b:
            bits.append(g)
        _, s, done = cand[g]
    return bits


if __name__ == "__main__":
    rng = random.Random(2026)          # fixed seed: the same output every run
    print(f"secret exponent: {len(BITS)} bits; noise sigma {NOISE} cycles")
    for j in (1000, 2000, 4000):
        found = 0
        for _ in range(10):
            ys, ts = measure(j, rng)
            found += attack(ys, ts, len(BITS)) == BITS
        print(f"{j:5} timings: exponent recovered in {found} of 10 attacks")
    ys, ts = measure(4000, rng, blind=True)
    got = attack(ys, ts, len(BITS))
    right = sum(a == b for a, b in zip(got[1:], BITS[1:]))
    print(f"blinded, 4000 timings: {right} of {len(BITS) - 1} unknown bits right")
```

</details>

With 1000 timings a wrong decision somewhere among 30 bits is likely, and the greedy attack, which never backtracks, fails. With 4000 it recovers the exponent every time. Figure 2 follows one attack with 4000 timings. Along the correct path the residual variance falls, with two small upticks caused by sampling noise, from 1186 to 962 cycles squared, while the rejected guess at each step sits above it. A second run is forced to take the wrong guess at bit 10; from there on its variance climbs, which is the error detection Kocher described.

![Variance of the measured time minus the predicted squarings, against the index of the bit just guessed, for 4000 simulated timings. Along the correct path (red) the variance falls steadily from 1186 to 962. The rejected guess at each step (grey points) lies above it. A path forced to guess bit 10 wrongly (blue, dashed) rises from that bit on to 1310 and never comes back.](figures/kocher-variance.svg)

*Figure 2. Residual variance as the attack proceeds. Right guesses lower it; after a wrong guess it only grows.*

The red line falls by about 8 cycles squared per bit. Independent squarings would give more: with $N/(3R) = 0.266$, the variance of one squaring's time is $10^2 \times 0.266 \times 0.734 = 19.5$. Consecutive Montgomery products are not quite independent, because a product that needed the subtraction leaves a smaller result, which makes the next squaring less likely to need one. The derivation is an approximation, and the simulated attack still recovers the key.

> [!DEEPER] Going deeper
> Dhem, Koeune, Leroux, Mestré, Quisquater and Willems replaced the variance by a simpler statistic in "A Practical Implementation of the Timing Attack" (CARDIS 1998), against an early version of the CASCADE smart card, which used Montgomery multiplication. For each guess they split the messages into two groups by whether the next predicted operation needs the final subtraction, and compare the mean times of the groups. Under the right guess the groups differ by about the cost of the subtraction; under the wrong guess the split is unrelated to the real operations and the means agree. They reported breaking a 512-bit key in a few minutes from 300,000 timing measurements, and 128-bit keys in seconds from fewer than 10,000. The same idea, a statistic of the measured time conditioned on a predicted intermediate value, returns in [correlation power analysis](/correlation-power-analysis#question) with power samples in place of times.

<Quiz id="q3" />

<Quiz id="q4" />

## Chosen inputs near a factor: Schindler and Brumley-Boneh {#crt}

Most RSA implementations decrypt with the [Chinese remainder theorem](/public-key-operations-in-hardware#crt): they compute $c^{d_p} \bmod p$ and $c^{d_q} \bmod q$ and combine the two. Kocher's attack needs the intermediate values, which now depend on the secret primes, so it does not apply. Kocher already pointed to another weakness: CRT starts by reducing $c$ modulo $p$ and $q$, and the time of that step depends on whether $c$ is above or below a prime. In RSAREF with a 512-bit modulus he measured an average of 42.1 µs for the reduction when $c < p$ and 73.9 µs when $c > p$.

**Schindler's sawtooth.** In 2000 Schindler found a stronger signal in the exponentiation itself. The multiplications in $c^{d_q} \bmod q$ use the Montgomery form of $c \bmod q$, and each needs the final subtraction with probability proportional to that operand. The attacker chooses the operand. She picks a value $g$ and sends $u = g R^{-1} \bmod N$ (each half of the toy key has its own public radix $R = 2^{16}$); the victim's conversion into Montgomery form multiplies by $R$, so the operand modulo $q$ becomes $g \bmod q$. As $g$ grows towards $q$, the operand grows, extra subtractions become more frequent and decryption slows down. Just past $q$ the operand $g - q$ is tiny and the time drops sharply. The same happens at every multiple of $q$, and of $p$. Figure 3 shows the toy key, with each point averaged over 32 neighbouring values of $g$.

![Average simulated decryption time of the toy key, each point over 32 neighbouring values, for g from 1000 to 190000. The time rises from about 4879 cycles as g grows and drops sharply just after each multiple of q (57037, 114074, 171111) and, slightly later, after each multiple of p (60013, 120026, 180039), giving a sawtooth whose highest points are near 4977 cycles.](figures/crt-sawtooth.svg)

*Figure 3. Mean decryption time against the chosen value. Each drop marks a multiple of a secret prime.*

**Binary search for q.** Brumley and Boneh turned the sawtooth into a search, bit by bit from the top. Suppose the attacker knows the top bits of $q$. Let $g$ be those bits followed by zeros, so $g < q$, and let $g_{\mathrm{hi}}$ be $g$ with the next bit set. If that bit of $q$ is 1, both values lie below $q$ on the same rising slope and their times are close. If it is 0, then $g < q < g_{\mathrm{hi}}$: $g_{\mathrm{hi}}$ has passed the drop and $T(g) - T(g_{\mathrm{hi}})$ is large. Each time is averaged over a neighbourhood of consecutive values. The toy search uses 64 values and calls a difference above 13 cycles a 0.

```python id="crt-search"
if __name__ == "__main__":
    rng = random.Random(2026)
    g, calls = 1 << 15, 0              # q has 16 bits, so its top bit is 1
    for i in range(14, 6, -1):         # learn bits 14 down to 7 of q
        ghi = g | (1 << i)             # g with bit i set
        delta = hood_time(g, rng) - hood_time(ghi, rng)
        calls += 2 * HOOD
        bit = 0 if delta > LIMIT else 1     # a large drop: q lies between g and ghi
        g = ghi if bit else g
        print(f"bit {i:2}: T(g) - T(g_hi) = {delta:6.1f} cycles -> {bit}")
    q = next(x for x in range(g, g + (1 << 7)) if N % x == 0)
    print(f"{calls} timed decryptions; q lies in [{g}, {g + 128}); trial division gives q = {q}")
    print(f"check: q == Q is {q == Q}, p = N / q = {N // q}")
```

```text id="crt-out"
bit 14: T(g) - T(g_hi) =  -29.7 cycles -> 1
bit 13: T(g) - T(g_hi) =   24.1 cycles -> 0
bit 12: T(g) - T(g_hi) =   -7.0 cycles -> 1
bit 11: T(g) - T(g_hi) =   -8.9 cycles -> 1
bit 10: T(g) - T(g_hi) =    5.6 cycles -> 1
bit  9: T(g) - T(g_hi) =    3.8 cycles -> 1
bit  8: T(g) - T(g_hi) =   40.4 cycles -> 0
bit  7: T(g) - T(g_hi) =   -9.4 cycles -> 1
1024 timed decryptions; q lies in [56960, 57088); trial division gives q = 57037
check: q == Q is True, p = N / q = 60013
```

<details><summary>Full program</summary>

```python title="crt_attack.py"
# crt_attack.py: Schindler's observation used as Brumley and Boneh did, on the toy RSA-CRT key.
import random
from toyrsa import P, Q, N, D, Mont, timed_pow

mp, mq = Mont(P, 16), Mont(Q, 16)      # each half uses R = 2^16
BP = [int(b) for b in bin(D % (P - 1))[2:]]
BQ = [int(b) for b in bin(D % (Q - 1))[2:]]
RINV = pow(1 << 16, -1, N)             # public: the attacker sends g * R^-1 mod N
NOISE, HOOD, LIMIT = 20, 64, 13        # noise sigma, neighbourhood size, decision limit


def decrypt_time(u, rng):
    """Cycles of both half exponentiations of a CRT decryption of u, plus noise."""
    return (timed_pow(mp, mp.to(u % P), BP)[1] + timed_pow(mq, mq.to(u % Q), BQ)[1]
            + rng.gauss(0, NOISE))


def hood_time(g, rng):
    """Average time over the neighbourhood g, g+1, ..., g+HOOD-1 (Montgomery forms)."""
    return sum(decrypt_time(x * RINV % N, rng) for x in range(g, g + HOOD)) / HOOD


if __name__ == "__main__":
    rng = random.Random(2026)
    g, calls = 1 << 15, 0              # q has 16 bits, so its top bit is 1
    for i in range(14, 6, -1):         # learn bits 14 down to 7 of q
        ghi = g | (1 << i)             # g with bit i set
        delta = hood_time(g, rng) - hood_time(ghi, rng)
        calls += 2 * HOOD
        bit = 0 if delta > LIMIT else 1     # a large drop: q lies between g and ghi
        g = ghi if bit else g
        print(f"bit {i:2}: T(g) - T(g_hi) = {delta:6.1f} cycles -> {bit}")
    q = next(x for x in range(g, g + (1 << 7)) if N % x == 0)
    print(f"{calls} timed decryptions; q lies in [{g}, {g + 128}); trial division gives q = {q}")
    print(f"check: q == Q is {q == Q}, p = N / q = {N // q}")
```

</details>

The two 0 bits give large positive differences, 24.1 and 40.4 cycles. The 1 bits give negative differences or small positive ones, at most 5.6 cycles, so a limit of 13 cycles separates the two cases. The search stops at bit 7, because below that the neighbourhood of 64 values would straddle $q$ itself. The remaining 128 candidates are tried by dividing $N$, and the key is factored after 1024 timed decryptions. The search starts below both primes and finds the smaller one, as Brumley and Boneh noted for OpenSSL. At full size an attacker stops halfway: once the top half of the bits of $q$ is known, Coppersmith's lattice method finds the rest.

**The published attack.** Brumley and Boneh attacked OpenSSL's RSA decryption in 2003 (USENIX Security), which used CRT, sliding windows, Montgomery multiplication and Karatsuba multiplication. Two effects pull in opposite directions there. Extra subtractions make $g$ just below $q$ slower, as above. But when $g$ is just above $q$, the operand $g \bmod q$ is short, and OpenSSL multiplies numbers of unequal length with its ordinary quadratic routine instead of the faster Karatsuba method, which makes it slower. Which effect wins depends on the bit position, so they decided each bit by the size of $|T(g) - T(g_{\mathrm{hi}})|$ alone. Sliding windows multiply by $g$ only rarely, so each time was the sum over a neighbourhood of 400 values, each measured 7 times with the median kept. For a 1024-bit modulus, recovering the top 256 bits of $q$ took

$$
2 \times 400 \times 7 \times 256 = 1433600
$$

queries, about two hours.

<Quiz id="q5" />

## Timing across a network {#remote}

It used to be believed that network delays and busy servers drown such small differences. Brumley and Boneh mounted their attack between two processes on one machine and from a client to an Apache web server with mod_ssl in another building about half a mile away, with three routers and several switches in between, and extracted the private key in both settings. They argued that the same holds between two virtual machines on one computer.

Two facts explain why noise does not save the victim. The noise does not depend on the secret, so it averages away: averaging $n$ repetitions shrinks its standard deviation by a factor $\sqrt{n}$, and the number of measurements needed grows with the square of the noise, as in the PIN attack. And the attacker can filter. Network delays are not Gaussian; they have a hard floor and a long tail of late answers. Crosby, Wallach and Riedi measured this in 2009 (ACM Transactions on Information and System Security). Filters that keep a low percentile of the response times beat the mean and the median, and even the minimum, which turned out noisier than a low percentile. With such filters they reported measuring processing-time differences to 15-100 µs across the Internet and to about 100 ns on a local network. With 1000 measurements a simulated attacker distinguished 200 ns differences on the local network and 30 µs over the wide-area link. Bernstein used the same averaging in 2005 to recover an AES key from the response times of a server, with cache hits and misses as the source of the variation; [cache attack classes](/cache-attack-classes#time-driven) works through that attack.

**Lucky Thirteen.** Remote timing also broke a protocol. In TLS up to version 1.2, a record protected with CBC encryption carries a MAC computed before the padding is added. The receiver decrypts, removes the padding and then computes the MAC over what remains. With HMAC-SHA-1, a message of $\ell$ bytes, counting the 13-byte record header that gave the attack its name, costs 4 compression-function evaluations up to 55 bytes and one more for every further 64. A ciphertext the attacker has modified decrypts to garbage whose last bytes the receiver reads as the padding length, so the amount of MAC work, and the time before the error message, depends on a few bytes of plaintext. AlFardan and Paterson showed this in 2013 (IEEE S&P). The difference is a few compression functions of about 500 to 1000 cycles each, under a microsecond. By averaging over many connections and choosing the modifications cleverly, they reported recovering a full block of plaintext against OpenSSL with roughly $2^{23}$ TLS sessions from the same local network segment. The fix made decryption do the same MAC work whatever the padding says. In the longer run, TLS 1.3 kept only authenticated-encryption ciphers.

## Defences and what they cost {#defences}

A timing attack is a chain: the attacker's inputs determine values inside the computation, those values determine how long each operation takes, the operations add up to the measured time, and statistics over many measurements extract the secret. Each defence cuts or weakens one link, as Figure 4 shows.

![A chain of five boxes from top to bottom: the attacker's inputs, internal values, time of each operation, the total time measured, and statistics over many runs. Beside each link a defence is written. Blinding cuts the first link: the internal values become random to the attacker. Constant-time code cuts the second: the time ignores the data. Random delays only weaken the third: they cost the attacker more samples. Retry limits weaken the last: fewer runs per secret.](figures/defences.svg)

*Figure 4. Where each defence acts on a timing attack. Solid lines cut a link; dashed lines only weaken it.*

**Constant-time code.** If no operation's time depends on secret data, there is nothing to measure. For a compare, that means reading every byte and testing the combined difference once. For RSA it means a Montgomery multiplication that always computes the subtraction and selects the result with a mask, and a [fixed-window exponentiation](/public-key-operations-in-hardware#windows) in which a zero digit still multiplies, by 1. The table entry must then be read without a secret-dependent address, by [scanning the whole table](/constant-time-programming#lookup), because [the cache leaks the address](/cache-attacks-on-public-key-code#percival) otherwise. [Constant-time programming](/constant-time-programming) gives the rules and shows how compilers can undo them. The cost is often small: a fixed window of 4 bits does fewer multiplications than square-and-multiply, and the price is the always-executed subtraction and the table scan.

**Blinding.** Kocher's attack and Schindler's both need the attacker to know, or choose, the values the exponentiation works on. Blinding takes that away. Before decrypting $c$, the victim picks a fresh random $r$ and computes $c' = c\,r^e \bmod N$. It exponentiates $c'$, gets $c'^d = m\,r$, and multiplies by $r^{-1}$. Figure 5 follows it on the toy key $N = 3233$ with $e = 17$, $d = 2753$ and $r = 7$.

![Four boxes from top to bottom joined by arrows. The ciphertext c = 2790, known to the attacker, is multiplied by r^e mod N with a fresh secret r = 7, so r^e = 2369 and the blinded value is c' = 1258, which looks random to the attacker. The timed exponentiation computes c'^d mod N = 455, which is 65 times 7. Multiplying by r^-1 = 462 gives m = 65, the same result as without blinding.](figures/blinding.svg)

*Figure 5. Base blinding on the toy key 3233. The exponentiation never sees the attacker's value.*

Blinding works because it breaks the correlation the statistics need. The attacker's prediction for each guess is computed from $c$, but the victim's operation times depend on $c'$, which is uniformly random and unknown to her. The predicted times under both guesses are unrelated to the real ones, both leave the same residual variance, and the choice between them is a coin toss. The last line of the toy attack's output shows it: with blinding, 4000 timings give 15 of 30 bits right, exactly chance. Schindler's attack fails the same way, because the attacker no longer controls the operand.

The cost is a few modular multiplications per decryption. Computing $r^e$ with $e = 65537 = 2^{16} + 1$ takes 16 squarings and 1 multiplication, and $r^{-1}$ needs a modular inversion. Kocher proposed a cheaper way: keep a blinding pair and square both factors before every decryption, which costs 2 squarings, so the pair changes each time without a new inversion. Brumley and Boneh quoted a penalty of 2% to 10%, depending on the implementation, and OpenSSL turned blinding on by default after their paper. The factor must change every time: a fixed pair could itself be recovered by a timing attack, which would leave the exponent exposed again.

Base blinding hides the operands but leaves the average number of multiplications, and so the Hamming weight of $d$. **Exponent blinding** uses $d' = d + k\,\varphi(N)$ for a fresh random $k$ instead. The result is the same because $c^{\varphi(N)} \equiv 1$, and the bits of the exponent change on every run. A 64-bit $k$ adds 64 bits to a 2048-bit exponent, about 3.1% more squarings.

**Random delays.** Adding a random delay looks like a defence, but it only adds noise, and noise costs the attacker measurements, growing with its square. Kocher's example: if an exponentiation whose timing varies with a standard deviation of 10 ms falls to 1000 measurements, a random delay with a standard deviation of 1 s raises that to about $1000 \times (1000/10)^2 = 10^7$. AlFardan and Paterson made the same estimate for Lucky Thirteen. With noise of about 10 compression functions, a delay uniform between 0 and 50 compression functions raises the noise variance from $10^2$ to $10^2 + 50^2/12$, the variance of a uniform delay of width 50, and so the measurements needed for a 90% success rate from 100 to about $100 \times (10^2 + 50^2/12)/10^2 \approx 308$, while it slows every decryption by 25 compression functions on average.

**Fewer runs per secret.** A retry counter on a PIN check and a key that is used only a limited number of times both limit how many measurements an attacker can collect. They complement the other defences and are not a substitute for them.

| Defence | Stops | Leaves open | Cost |
|---|---|---|---|
| Constant-time compare | early-exit leaks | the length, which must be public | reads every byte |
| Constant-time exponentiation | Kocher, Schindler, early exits in arithmetic | cache leaks if the table is indexed directly | always-executed subtraction, table scan |
| Base blinding | Kocher, Schindler, Brumley-Boneh | the Hamming weight of $d$; single-trace leaks | a few products per decryption |
| Exponent blinding | the above and the Hamming weight | single-trace leaks | a longer exponent |
| Random delays | nothing | everything, at a higher sample count | slower answers |

Whether a defence worked is decided by measurement. The standard method times the code on two classes of input, a fixed one and random ones, interleaved, and applies Welch's t-test to the two sets of times; [testing for timing leaks](/testing-for-timing-leaks-welch-and-dudect) derives the test and what a pass does and does not prove.

<Quiz id="q6" />

<Quiz id="q7" />

## Testing a compare function: an interview question {#exercise}

**Problem.** An interviewer hands you a function `verify(tag, expected)` that compares two 16-byte tags and returns true or false. How would you test whether its time leaks information about `expected`?

> [!SOLUTION] Show solution
>
> 1. Fix a secret `expected` and choose input classes that differ in what an early exit would reveal: tags that are wrong in their first byte, and tags that match in the first 15 bytes and are wrong only in the last. An early-exit compare takes longest on the second class.
> 2. Add a class of random tags, and use a fixed-versus-random comparison as well, because a leak may follow some other pattern than the position of the first difference.
> 3. Time many calls with the finest clock available, pinned to one core, with the classes interleaved in random order so that drifts in frequency or temperature affect all classes alike.
> 4. Compare the classes with Welch's t-test and treat $|t|$ above about 4.5 as a leak, the threshold that leakage tests use. Crop the slowest measurements, which come from interrupts, before testing.
> 5. Read the compiled code for branches or memory addresses that depend on the tags, at the optimisation level that ships. A test that passes shows only that no leak was found at that sample size, which is why the code inspection belongs to the answer.

The interviewer's likely follow-up is what to do if the test fails: replace the compare with one that reads every byte and combines the differences, and then run the same test again.

<Quiz id="q8" />

## Sources {#sources}

- Paul C. Kocher, "Timing Attacks on Implementations of Diffie-Hellman, RSA, DSS, and Other Systems", CRYPTO 1996.
- Jean-François Dhem, François Koeune, Philippe-Alexandre Leroux, Patrick Mestré, Jean-Jacques Quisquater and Jean-Louis Willems, "A Practical Implementation of the Timing Attack", CARDIS 1998.
- Werner Schindler, "A Timing Attack against RSA with the Chinese Remainder Theorem", CHES 2000.
- David Brumley and Dan Boneh, "Remote Timing Attacks are Practical", USENIX Security Symposium 2003.
- Scott A. Crosby, Dan S. Wallach and Rudolf H. Riedi, "Opportunities and Limits of Remote Timing Attacks", ACM Transactions on Information and System Security, 2009.
- Nadhem J. AlFardan and Kenneth G. Paterson, "Lucky Thirteen: Breaking the TLS and DTLS Record Protocols", IEEE Symposium on Security and Privacy 2013.
