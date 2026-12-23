---
title: "Physically Unclonable Functions: SRAM, Arbiter and Ring-Oscillator PUFs, Metrics and Fuzzy Extractors"
slug: "physically-unclonable-functions"
date: "2026-12-24"
updated: "2026-12-24"
description: "A physically unclonable function turns the random manufacturing variation of a chip into a fingerprint and a key that is never stored. This chapter builds arbiter, ring-oscillator and SRAM PUFs as models, measures them, turns their noisy bits into a stable key with a fuzzy extractor, and shows how machine learning clones an arbiter PUF."
tags: [hardware-security, puf, arbiter-puf, ring-oscillator-puf, sram-puf, fuzzy-extractor, modelling-attacks, key-generation]
series: "hardware-security"
series_order: 147
teaches: [hws-puf-concept, hws-puf-types, hws-puf-metrics, hws-fuzzy-extractor, hws-puf-modelling-attacks]
mentions: [hws-key-lifecycle]
prerequisites: [logic-locking-and-the-sat-attack]
merged_from: []
---

A chip's root key usually sits in fuses or in flash. Both keep the key while the power is off, and both can be read by an attacker who removes the package and probes or images the memory. A physically unclonable function (PUF) avoids storing the key at all. Two chips made from the same masks on the same wafer are never quite identical: the doping, the width of each transistor and the thickness of each wire vary a little. A PUF is a small circuit that measures some of that variation and turns it into bits. The bits are the same each time the chip powers up (almost), they differ from chip to chip, and nobody, the manufacturer included, can choose them or make a second chip with the same ones.

The idea first appeared in optics: in 2002 Pappu, Recht, Taylor and Gershenfeld shone a laser through a plastic token filled with glass beads and used the speckle pattern as the token's response (Science). In the same year Gassend, Clarke, van Dijk and Devadas showed that the delays of identically designed circuits on different chips differ enough to tell the chips apart, and proposed authenticating a chip by asking it questions only that chip can answer (ACM CCS). This chapter follows that silicon line. It defines PUFs and their two families, builds the three classic designs as Python models, measures them with the standard metrics, turns noisy bits into a stable key with a fuzzy extractor, and then shows how a machine-learning model clones an arbiter PUF and what XOR PUFs do about it. Every PUF here is a simulated model with stated parameters; no real device is measured.

**Prerequisites:** [Logic locking](/logic-locking-and-the-sat-attack) for the supply-chain threats that PUFs also help with, and [the life of a key](/crypto-essentials-for-hardware-security#lifecycle) for where key storage fits.

## Challenges, responses and what unclonable means {#concept}

A PUF is used like a function. You give it a **challenge** $c$ (a bit string), and it returns a **response** $r$. The pair $(c, r)$ is a **challenge-response pair** (CRP). What makes it physical is that the mapping from $c$ to $r$ is set by the chip's random structure, which nobody wrote down.

> [!DEFINITION] Physically unclonable function
> A PUF is a physical system that maps challenges to responses so that:
> 1. **Evaluable**: a response is cheap to obtain.
> 2. **Unique**: the same challenge gives different responses on different instances.
> 3. **Reproducible**: the same instance and challenge give the same response up to a small amount of noise.
> 4. **Physically unclonable**: no one, the manufacturer included, can make a second instance with the same behaviour.
> 5. **Unpredictable**: knowing some CRPs does not let anyone predict the response to a new challenge.

Two of these properties need care. Reproducible allows small differences: a PUF measures tiny analog differences, so a few response bits flip from one reading to the next with temperature, supply voltage, ageing and noise. Every use of a PUF must tolerate that. Physically unclonable says nothing about software: it means you cannot build another chip with the same physics, and it does not mean the behaviour cannot be predicted by a program. Unpredictability is the separate, harder claim, and the [modelling attacks](#modelling) at the end of this chapter break it for the simplest designs.

### Strong and weak PUFs {#strong-weak}

PUFs fall into two families by how many CRPs they have.

- A **strong PUF** has so many challenges that an attacker with the chip for a while cannot read them all; the count grows exponentially with the circuit's size. The arbiter PUF below has $2^{64}$ challenges for 64 stages.
- A **weak PUF** has few challenges, often one response bit per cell, so an attacker with access to its interface could read everything. An SRAM PUF of 4 KiB gives one fixed pattern of $4096 \times 8 = 32{,}768$ bits.

"Weak" describes the interface; it says nothing about the quality of the bits. A weak PUF is safe only if its responses never leave the chip, which is why weak PUFs are used to generate keys. A strong PUF can expose responses, because each one is used once.

### Identification, authentication and keys {#uses}

PUFs are used in three ways.

1. **Identification.** Read a response once and keep it as the chip's fingerprint. Later, read it again and compare. This finds [counterfeit](/supply-chain-counterfeits-and-split-manufacturing#counterfeit-types) or swapped chips, but a fingerprint that is read out can also be copied into a fake chip that simply replays it.
2. **Authentication with a CRP database.** Suh and Devadas described the protocol in 2007 (DAC), and the [supply-chain chapter](/supply-chain-counterfeits-and-split-manufacturing#provenance) used it for unclonable identities. While a trusted party still holds the genuine chip, it applies many random challenges and stores the CRPs. To check a chip in the field, it sends a challenge from the database that has never been used, compares the answer with the stored response, accepts if they are close, and deletes that CRP. Since each challenge is used once, an eavesdropper cannot replay a recorded response, although every recorded pair is still a training example for the modelling attacks later in this chapter. The protocol needs no cryptography on the chip, which suits RFID tags, but it relies on unpredictability: if responses can be predicted, a fake chip can answer new challenges.
3. **Key generation.** A weak PUF's bits, corrected and hashed, become a secret key that exists only while the chip is powered. The key can then wrap the other keys kept in flash, as the root of a [key ladder](/keys-in-hardware#key-ladder).

<Quiz id="q1" />

## The arbiter PUF {#arbiter}

The arbiter PUF is the classic strong PUF. A rising edge is launched into two paths that are designed to be equally long. The paths pass through $n$ switch stages; challenge bit $c_i$ sets stage $i$ to pass the two signals straight through ($c_i = 0$) or to swap them ($c_i = 1$). At the end, an **arbiter**, a latch, decides which edge arrived first. Manufacturing variation makes every stage's delays slightly different, so for a given challenge one path is faster on this chip and the other on the next.

![Three switch stages between a launch point on the left and an arbiter latch on the right. Stage 1 has c = 0 and passes the two paths straight. Stages 2 and 3 have c = 1 and swap them, so the path that entered on top, drawn in blue, moves to the bottom after stage 2 and back to the top after stage 3. Under the latch: r = 1 if the edge on the top input arrives first, r = 0 if the edge on the bottom input does.](figures/arbiter-puf.svg)

*Figure 1. A three-stage arbiter PUF with challenge 011. A crossed stage swaps which physical path each edge takes.*

The design was built and measured by Devadas's group at MIT (Lim and colleagues, IEEE Transactions on VLSI Systems, 2005). In Suh and Devadas's summary, a 64-stage arbiter PUF made in a 0.18 µm process gave different responses on two chips for 23% of challenges and changed between repeated measurements on one chip for 0.7%. Heating from 20 to 70 °C raised that noise to 4.8%, and a ±2% supply change to 3.7%. The ideal for chips is 50%; they explain the 23% by skew from auto-routed wires and the latch, which favours one answer on every chip.

### The additive delay model {#delay-model}

Why the arbiter PUF can be modelled, and later attacked, follows from one recurrence. Let $\Delta_i$ be the arrival time of the top edge minus that of the bottom edge after stage $i$, with $\Delta_0 = 0$. A straight stage adds its own difference $\delta_i^0$. A crossed stage swaps the edges, which negates the difference, and adds $\delta_i^1$. With $s_i = 1 - 2c_i$ (so $s_i = 1$ for straight and $-1$ for crossed):

$$
\Delta_i = s_i\,\Delta_{i-1} + \delta_i^{c_i}.
$$

**A three-stage example.** Take stage differences $\delta^0 = (2, -3, 1)$ ps for straight and $\delta^1 = (-1, 1, 4)$ ps for crossed, and the challenge $c = 011$ of Figure 1:

$$
\begin{aligned}
\Delta_1 &= 0 + 2 = 2,\\
\Delta_2 &= -2 + 1 = -1,\\
\Delta_3 &= 1 + 4 = 5.
\end{aligned}
$$

The top edge arrives 5 ps after the bottom edge, so the response is $r = 0$.

Unrolling the recurrence gives a sum in which each stage's delay is multiplied by the signs of all the stages after it. Split each stage delay into a part that does not depend on the bit and a part that does, $\delta_i^{c_i} = \alpha_i + s_i\beta_i$ with $\alpha_i = (\delta_i^0 + \delta_i^1)/2$ and $\beta_i = (\delta_i^0 - \delta_i^1)/2$. Collecting terms gives

$$
\Delta_n = \mathbf{w} \cdot \boldsymbol{\Phi}, \qquad \Phi_i = \prod_{j=i}^{n} s_j,\quad \Phi_{n+1} = 1,
$$

with weights $w_1 = \beta_1$, $w_i = \beta_i + \alpha_{i-1}$ for $2 \le i \le n$, and $w_{n+1} = \alpha_n$. The response is $r = 1$ when $\mathbf{w} \cdot \boldsymbol{\Phi} < 0$.

Check it on the example. Here $\alpha = (0.5, -1, 2.5)$ and $\beta = (1.5, -2, -1.5)$, so $\mathbf{w} = (1.5, -1.5, -2.5, 2.5)$. The signs are $s = (1, -1, -1)$, so $\boldsymbol\Phi = (1, 1, -1, 1)$, and

$$
\mathbf{w}\cdot\boldsymbol\Phi = 1.5 - 1.5 + 2.5 + 2.5 = 5,
$$

the same 5 ps.

The model's code is short. `features` turns challenges into the parity vector $\boldsymbol\Phi$, and an instance is just its $n + 1$ weights, drawn from a normal distribution as most modelling studies do. Noise is a fresh small random change to every weight at each evaluation.

```python id="model-core"
def features(C):
    """phi_i = (1 - 2 c_i)(1 - 2 c_{i+1}) ... (1 - 2 c_{n-1}) for i = 0..n-1, and a last feature 1."""
    s = 1 - 2 * np.asarray(C, dtype=np.int64)
    phi = np.cumprod(s[:, ::-1], axis=1)[:, ::-1]
    return np.hstack([phi, np.ones((len(s), 1), dtype=np.int64)]).astype(float)


class ArbiterPUF:
    def __init__(self, n, rng, noise=0.0):
        self.n, self.noise = n, noise
        self.w = rng.normal(0.0, 1.0, n + 1)

    def delta(self, C, rng=None):
        d = features(C) @ self.w
        if rng is not None and self.noise > 0:
            d = d + rng.normal(0.0, self.noise * np.sqrt(self.n + 1), len(d))
        return d

    def eval(self, C, rng=None):
        return (self.delta(C, rng) < 0).astype(np.uint8)
```

<details><summary>Full program</summary>

```python title="puf_model.py" id="model-full"
"""Simulated PUFs for the chapter (numpy only; the caller seeds every generator).

ArbiterPUF is the additive delay model: an instance draws n + 1 weights from N(0, 1), a challenge of n bits maps to
parity features phi, the delay difference is w . phi and the response is 1 when it is negative (top path first).
Noise: each evaluation adds N(0, noise^2) to every weight, that is N(0, noise^2 (n + 1)) to the difference.
XorArbiterPUF XORs k independent chains that get the same challenge. sram_read powers up SRAM cells with a fixed
mismatch m and fresh noise. rep_encode and rep_decode are the repetition code of the fuzzy extractor.
"""
import numpy as np


def features(C):
    """phi_i = (1 - 2 c_i)(1 - 2 c_{i+1}) ... (1 - 2 c_{n-1}) for i = 0..n-1, and a last feature 1."""
    s = 1 - 2 * np.asarray(C, dtype=np.int64)
    phi = np.cumprod(s[:, ::-1], axis=1)[:, ::-1]
    return np.hstack([phi, np.ones((len(s), 1), dtype=np.int64)]).astype(float)


class ArbiterPUF:
    def __init__(self, n, rng, noise=0.0):
        self.n, self.noise = n, noise
        self.w = rng.normal(0.0, 1.0, n + 1)

    def delta(self, C, rng=None):
        d = features(C) @ self.w
        if rng is not None and self.noise > 0:
            d = d + rng.normal(0.0, self.noise * np.sqrt(self.n + 1), len(d))
        return d

    def eval(self, C, rng=None):
        return (self.delta(C, rng) < 0).astype(np.uint8)


class XorArbiterPUF:
    def __init__(self, n, k, rng, noise=0.0):
        self.chains = [ArbiterPUF(n, rng, noise) for _ in range(k)]

    def eval(self, C, rng=None):
        r = np.zeros(len(C), dtype=np.uint8)
        for chain in self.chains:
            r ^= chain.eval(C, rng)
        return r


def sram_read(m, sigma, rng):
    """One power-up of cells with mismatch m: a cell starts at 1 when m plus fresh noise is positive."""
    return (m + rng.normal(0.0, sigma, m.shape) > 0).astype(np.uint8)


def rep_encode(s, n):
    """Repetition code: every secret bit is written n times."""
    return np.repeat(np.asarray(s, dtype=np.uint8), n)


def rep_decode(x, n):
    """Majority vote over each block of n bits (n odd)."""
    return (np.asarray(x).reshape(-1, n).sum(axis=1) > n // 2).astype(np.uint8)
```

</details>

The derivation can be checked by brute force. The next program gives every stage of a 64-stage PUF four separate path delays (straight top, straight bottom and the two crossing wires, each about 100 ps), races the two edges through the stages one by one, and compares the result with $\mathbf{w}\cdot\boldsymbol\Phi$ for 1000 random challenges.

<details><summary>Full program</summary>

```python title="race.py"
"""Race two edges through a 64-stage arbiter PUF and compare with the additive model w . phi (seed 2026)."""
import numpy as np
from puf_model import features

rng = np.random.default_rng(2026)
n = 64
a, b, c, d = rng.normal(100, 2, (4, n))     # ps: straight top, straight bottom, crossed down, crossed up

def race(ch):
    top = bot = 0.0
    for i in range(n):
        top, bot = (top + a[i], bot + b[i]) if ch[i] == 0 else (bot + d[i], top + c[i])
    return top - bot                        # positive: the bottom edge wins

d0, d1 = a - b, d - c                       # what a straight or a crossed stage adds to the difference
alpha, beta = (d0 + d1) / 2, (d0 - d1) / 2
w = np.concatenate([[beta[0]], beta[1:] + alpha[:-1], [alpha[-1]]])

C = rng.integers(0, 2, (1000, n))
raced = np.array([race(ch) for ch in C])
model = features(C) @ w
print(f"race and model agree to within 1e-9 ps: {bool(np.abs(raced - model).max() < 1e-9)}")
print(f"same response for {np.sum((raced < 0) == (model < 0))} of {len(C)} challenges")
print(f"spread of the difference: std {raced.std():.1f} ps")
```

</details>

```text id="race-out" output-of="race"
race and model agree to within 1e-9 ps: True
same response for 1000 of 1000 challenges
spread of the difference: std 24.0 ps
```

The two agree exactly. Two consequences follow. First, the final difference is a sum of 65 small random terms, so its spread (24.0 ps here) is far smaller than the 6.4 ns each path takes; the arbiter has to resolve differences of a few picoseconds, and a challenge whose difference lands near zero gives a noisy bit. Second, and more important for security, the response is the sign of a **linear** function of $\boldsymbol\Phi$. Anyone who learns $\mathbf{w}$ can compute every response, and learning a linear separator from labelled examples is the most basic task in machine learning.

<Quiz id="q2" />

## The ring-oscillator PUF {#ro-puf}

A [ring oscillator](/supply-chain-counterfeits-and-split-manufacturing#aging-sensor) is an odd number of inverters in a loop; it oscillates at a frequency set by the delays of its inverters. Suh and Devadas proposed the ring-oscillator (RO) PUF in their 2007 paper. The chip has many identically laid-out oscillators. A challenge selects two of them, a counter counts each one's cycles over the same fixed window, and the response bit says which count is larger.

![A column of four identical ring oscillators feeds two multiplexers. Each multiplexer passes one oscillator to a counter. Counter a reads 20,150 and counter b reads 19,930 after the same window, and a comparator a > b outputs bit 1.](figures/ro-puf.svg)

*Figure 2. A ring-oscillator PUF compares the cycle counts of two oscillators over the same window.*

With friendly numbers: oscillators near 200 MHz counted for 100 µs give about 20,000 counts each. If oscillator a runs at 201.5 MHz and b at 199.3 MHz, the counters read 20,150 and 19,930, a gap of 220 counts, and the bit is 1. Counting over a long window turns a 1% frequency difference into hundreds of counts, so the RO PUF does not need the carefully balanced wiring of the arbiter PUF. Suh and Devadas point out that this makes it easier to implement on both ASICs and FPGAs.

**How many bits?** With $N$ oscillators there are $N(N-1)/2$ pairs, but the bits are not independent: if a is faster than b and b faster than c, then a is faster than c. All the information is in the order of the $N$ frequencies, and there are $N!$ orders, so at most $\log_2 N!$ bits come out. For 8 oscillators that is 15.3 bits from 28 pairs. Suh and Devadas give 133 bits for 35 oscillators and 8769 for 1024. The simple and safe choice is to use each oscillator in one pair only.

**Reliability.** Temperature slows every oscillator, but not all by the same amount, so two oscillators whose frequencies are close can swap order when the chip warms up. Suh and Devadas's fix is **1-out-of-$k$ masking**: at enrollment, look at $k$ candidate pairs, keep the one whose counts are furthest apart, and store which one was chosen as a public mask. The mask says which pairs were far apart; it says nothing about which oscillator of a pair was faster. The program below simulates 100 chips with 256 oscillators each: a 1% frequency spread, frequencies that fall by about 0.1% per degree with a coefficient that varies by 5% between oscillators, and a little counting noise. It enrolls at 25 °C and reads again at 85 °C.

<details><summary>Full program</summary>

```python title="ro_puf.py"
"""Ring-oscillator PUF: neighbour pairs against 1-out-of-8 masking, enrolled at 25 C, read at 85 C (seed 2026)."""
import numpy as np

rng = np.random.default_rng(2026)
CHIPS, ROS, K, F0, WINDOW = 100, 256, 8, 200e6, 100e-6
SPREAD, TCO, TCO_SPREAD, JITTER = 0.01, -0.001, 0.05, 0.0002

def counts(f0, tco, temp):
    """Cycles counted in the window: process and temperature set the frequency; a little noise per reading."""
    return np.floor(f0 * (1 + tco * (temp - 25)) * (1 + rng.normal(0, JITTER, ROS)) * WINDOW)

flips, masked_flips = 0, 0
for chip in range(CHIPS):
    f0, tco = F0 * (1 + rng.normal(0, SPREAD, ROS)), TCO * (1 + rng.normal(0, TCO_SPREAD, ROS))
    cold, hot = counts(f0, tco, 25), counts(f0, tco, 85)
    gap = cold[0::2] - cold[1::2]                      # 128 disjoint pairs (0,1), (2,3), ...
    bit_cold, bit_hot = gap > 0, hot[0::2] > hot[1::2]
    flips += np.sum(bit_cold != bit_hot)
    pick = np.abs(gap).reshape(-1, K).argmax(axis=1) + K * np.arange(ROS // 2 // K)   # the public mask
    masked_flips += np.sum(bit_cold[pick] != bit_hot[pick])
    if chip == 0:
        print(f"chip 0, pair 0 at 25 C: counts {cold[0]:.0f} and {cold[1]:.0f}, bit {int(bit_cold[0])}")
plain, masked = CHIPS * ROS // 2, CHIPS * ROS // 2 // K
print(f"neighbour pairs:     {flips} of {plain} bits flip at 85 C ({flips / plain:.2%})")
print(f"1-out-of-{K} masking: {masked_flips} of {masked} bits flip at 85 C ({masked_flips / masked:.2%})")
```

</details>

```text id="ro-out" output-of="ro_puf"
chip 0, pair 0 at 25 C: counts 19843 and 20048, bit 0
neighbour pairs:     1264 of 12800 bits flip at 85 C (9.88%)
1-out-of-8 masking: 1 of 1600 bits flip at 85 C (0.06%)
```

Plain neighbour pairs lose almost one bit in ten to a 60 °C change. Masking brings that down to 1 bit in 1600, at the price of eight times as many oscillators per bit: 256 oscillators now give 16 bits instead of 128. Suh and Devadas measured their design on 15 FPGAs with 1024 oscillators each and 1-out-of-8 masking. Two chips differed in 46.15% of response bits on average, and moving one chip from 20 to 120 °C and from 1.2 to 1.08 V changed 0.48% of its bits, about 0.6 bits of 128.

<Quiz id="q3" />

## The SRAM PUF and other weak PUFs {#sram-puf}

Every chip already contains a PUF: its SRAM. An SRAM cell is two inverters, each driving the other's input. Once written, the cell holds its value, but at power-up nothing has been written. Both nodes start near 0 V, and whichever inverter is slightly stronger pulls its side up first and wins. The winner is set by the threshold-voltage mismatch of the cell's transistors, which is random and fixed at manufacture.

![Top: an SRAM cell drawn as two cross-coupled inverters with nodes Q and Q-bar, beside the text "At power-up both nodes start near 0 V. The slightly stronger inverter pulls its side ahead and wins." Bottom: three rows of 16 squares, filled for 1 and empty for 0. Chip A's first and second power-ups agree except in one cell, outlined in red. Chip B's pattern disagrees with chip A's in about half of the cells.](figures/sram-startup.svg)

*Figure 3. SRAM start-up values form a fingerprint: stable on one chip, different between chips, with a few noisy cells.*

Guajardo, Kumar, Schrijen and Tuyls used the start-up values of SRAM on FPGAs as an intrinsic PUF for protecting designs (CHES 2007), and Holcomb, Burleson and Fu showed that power-up SRAM state both identifies a chip and, through its noisy cells, supplies [random numbers](/true-random-number-generators#rbg-chain) (IEEE Transactions on Computers, 2009). "Intrinsic" means the PUF is made of parts the chip has anyway, with no extra manufacturing step. The SRAM PUF is a weak PUF: the challenge is just an address. Its key must be read before any software writes that memory, and the memory must be cleared or locked afterwards.

A simple model captures the SRAM PUF's behaviour. Give each cell a fixed mismatch $m$, drawn from a normal distribution with spread 1, and add fresh noise with spread $\sigma$ at each power-up; the cell starts at 1 when $m$ plus the noise is positive. Cells with large $|m|$ always start the same way. Cells with $m$ near zero are the noisy ones, which is where both the bit errors and the randomness that Holcomb and colleagues used come from. For $\sigma = 0.25$ a cell disagrees with its own enrollment reading 11.0% of the time, an error rate that the [fuzzy extractor](#fuzzy) must handle.

> [!DEEPER] Going deeper
> **Error rate in closed form.** Two readings are $m + e_1$ and $m + e_2$ with independent normal noise. Their correlation is $\rho = 1/(1 + \sigma^2)$, and two zero-mean normal variables with correlation $\rho$ have different signs with probability $\arccos(\rho)/\pi$. For $\sigma = 0.25$, $\rho = 0.941$ and the probability is 0.110. Against the noise-free value $m$ alone the formula gives $\arctan(\sigma)/\pi = 0.078$; comparing with a noisy enrollment reading costs extra, which is why products often average several power-ups at enrollment.
>
> **Other designs.** The **butterfly PUF** builds the same bistable race out of two cross-coupled latches in FPGA fabric, for FPGAs that clear their block RAM when they are configured; latch and flip-flop PUFs do the same with standard cells. Optical and coating PUFs measure a token or a protective layer rather than transistors; a coating PUF has the property that drilling through the coating to probe the chip destroys the key.

## Measuring a PUF: uniformity, uniqueness and reliability {#metrics}

To compare PUF designs, and to set an acceptance threshold, we need numbers. Take $K$ chips and $m$ fixed challenges, so each chip gives an $m$-bit response $R$. The **fractional Hamming distance** $\mathrm{HD}(R, R')/m$ is the share of positions where two responses differ.

- **Uniformity**: the share of ones in one chip's response. Ideal: 50%.
- **Uniqueness** (inter-chip HD): the average fractional HD between the responses of every pair of different chips. Ideal: 50%, as for independent coin flips.
- **Reliability**: one minus the average fractional HD between a chip's enrollment response and later readings of the same chip (the **intra-chip HD**). Ideal: intra-HD 0%.
- **Bit aliasing**: for each response position, the share of chips that give 1 there. Ideal: 50% everywhere; a position where most chips agree is a bit an attacker can guess.

The program measures 20 simulated 64-stage arbiter PUFs with the model above (weight noise 0.1) on 128 fixed challenges, each read once at enrollment and 10 more times later.

<details><summary>Full program</summary>

```python title="metrics.py"
"""Uniformity, uniqueness and reliability of 20 simulated 64-stage arbiter PUFs (seed 2026)."""
from itertools import combinations
import numpy as np
from puf_model import ArbiterPUF

rng = np.random.default_rng(2026)
CHIPS, STAGES, BITS, READS, NOISE = 20, 64, 128, 10, 0.1
C = rng.integers(0, 2, (BITS, STAGES))            # the same 128 challenges for every chip
chips = [ArbiterPUF(STAGES, rng, NOISE) for _ in range(CHIPS)]
ref = np.array([p.eval(C, rng) for p in chips])   # enrollment: one noisy read per chip

ones = ref.mean(axis=1)
inter = np.array([np.mean(ref[a] != ref[b]) for a, b in combinations(range(CHIPS), 2)])
intra = np.array([np.mean(p.eval(C, rng) != ref[i]) for i, p in enumerate(chips) for _ in range(READS)])
alias = ref.mean(axis=0)

print(f"{CHIPS} chips, {STAGES} stages, {BITS}-bit responses, {READS} re-reads each, noise {NOISE}")
print(f"uniformity:   mean {ones.mean():.1%}, range {ones.min():.1%} to {ones.max():.1%}")
print(f"uniqueness:   inter-HD over {len(inter)} pairs, mean {inter.mean():.1%}, std {inter.std():.1%}")
print(f"reliability:  intra-HD over {len(intra)} re-reads, mean {intra.mean():.1%}, max {intra.max():.1%}")
print(f"bit aliasing: per-bit share of ones from {alias.min():.0%} to {alias.max():.0%}")
```

</details>

```text id="metrics-out" output-of="metrics"
20 chips, 64 stages, 128-bit responses, 10 re-reads each, noise 0.1
uniformity:   mean 48.6%, range 35.2% to 56.2%
uniqueness:   inter-HD over 190 pairs, mean 50.2%, std 5.8%
reliability:  intra-HD over 200 re-reads, mean 4.3%, max 9.4%
bit aliasing: per-bit share of ones from 20% to 75%
```

![Two histograms on one axis of fractional Hamming distance from 0% to 70%. The blue intra-HD histogram of 200 re-reads sits between 0% and about 10%, with mean 4.3%. The red inter-HD histogram of 190 chip pairs sits between about 38% and 64%, with mean 50.2%. There is a wide empty gap between them.](figures/hd-histograms.svg)

*Figure 4. Intra-HD and inter-HD of the 20 simulated arbiter PUFs. A verifier sets its threshold in the gap.*

The averages look ideal: 50.2% between chips and 4.3% within a chip. The model predicts the intra-HD: noise of 0.1 per weight gives two readings a correlation of $1/(1 + 0.1^2)$, so they disagree with probability $\arccos(1/1.01)/\pi = 4.5\%$. The spreads tell more. For 128 independent fair bits the inter-HD would have a standard deviation of $\sqrt{0.25/128} = 4.4\%$, but here it is 5.8%, and one chip's uniformity is as low as 35.2%. The cause is the last weight $w_{n+1}$: it adds the same constant to every challenge's delay difference, so each chip leans towards 0 or towards 1. This bias is random and differs from chip to chip, so it widens the spread but leaves the mean near 50%. The skew Suh and Devadas saw in silicon came from routing and the latch and was the same on every chip, which is what pulled their mean inter-chip distance down to 23%. Real evaluations report all four metrics, with their spreads, over many chips and over the full temperature and voltage range.

**Setting the threshold.** A verifier accepts a 128-bit response if it differs from the stored one in at most $t$ bits. A wrong chip answers like coin flips, so it is accepted with probability $P(\mathrm{Bin}(128, 0.5) \le t)$, the **false acceptance rate**. The right chip, with an error rate near 4.5%, is rejected with probability $P(\mathrm{Bin}(128, 0.045) > t)$, the **false rejection rate**. For $t = 25$ these are about $9.7 \times 10^{-13}$ and $1.1 \times 10^{-10}$. Both treat the bits as independent, which the spreads above show is optimistic, so in practice the threshold is checked against measured distributions.

<Quiz id="q4" />

## From noisy bits to a stable key: fuzzy extractors {#fuzzy}

Authentication can live with a few flipped bits; a key cannot. AES with one wrong key bit decrypts to garbage. The PUF's reading must therefore be corrected to exactly the enrollment reading before it is used. The tool is the **fuzzy extractor**, defined by Dodis, Reyzin and Smith (EUROCRYPT 2004). It has two procedures:

- $\mathrm{Gen}(w) \to (K, h)$ runs once at enrollment on the reading $w$ and outputs a key $K$ and **helper data** $h$.
- $\mathrm{Rep}(w', h) \to K$ runs at every power-up on a new reading $w'$ and returns the same $K$ whenever $w'$ is close enough to $w$.

The helper data is public: it can sit in ordinary flash or on a server. The construction splits into a **secure sketch**, which lets $w$ be recovered from $w'$ and $h$, and a **randomness extractor**, in practice a cryptographic hash, which turns the recovered $w$ into a uniform key.

**The code-offset construction.** Take an error-correcting code with encoder $C$ and decoder $D$. At enrollment, pick a random secret $s$ and publish $h = w \oplus C(s)$. Later, compute $w' \oplus h = C(s) \oplus (w \oplus w')$: a codeword with the PUF's bit errors on it. Decode to get $s$, then $w = h \oplus C(s)$, then $K = H(w)$.

![Enrollment: a random secret s is encoded into C(s), XORed with the reading w to give helper h, which is stored openly, and the key is H(w). Reproduction: a new reading w-prime is XORed with h, majority decoding gives s, re-encoding gives C(s), XOR with h gives back w, and hashing gives the same key.](figures/fuzzy-extractor.svg)

*Figure 5. The code-offset fuzzy extractor. The helper data is public; the key exists only while the chip runs.*

**A worked example with a repetition code.** The simplest code writes each secret bit five times. Let $s$ = `10`, so $C(s)$ = `11111 00000`. Suppose the enrollment reading is $w$ = `10110 01000`. The helper data is $h = w \oplus C(s)$ = `01001 01000`. At the next power-up two cells flip, one in each block, and the reading is $w'$ = `10010 01001`. Then $w' \oplus h$ = `11011 00001`. The first block has four ones and the second has one, so a majority vote gives $s$ = `10`, and $h \oplus C(s)$ = `10110 01000` is exactly $w$ again. Each block survives up to two flips out of five.

**How often does it fail?** If every bit flips independently with probability $p$, a block of $n$ (odd) fails when more than half of it flips, and a key of $m$ blocks fails when any block does:

$$
\begin{aligned}
P_{\text{block}} &= \sum_{i=(n+1)/2}^{n} \binom{n}{i} p^i (1-p)^{n-i},\\
P_{\text{key}} &= 1 - (1 - P_{\text{block}})^m.
\end{aligned}
$$

For $p = 0.1$ and $n = 5$, $P_{\text{block}} = 0.00856$; that looks small, but a 128-bit key has 128 blocks and fails with probability $1 - (1 - 0.00856)^{128} = 0.667$. The program checks this on the SRAM model with $\sigma = 0.25$: 200 devices, each enrolled once and reproduced 50 times.

```python title="fuzzy.py"
"""Code-offset fuzzy extractor with a repetition code on simulated SRAM start-up values (seed 2026)."""
import hashlib
import numpy as np
from puf_model import sram_read, rep_encode, rep_decode

rng = np.random.default_rng(2026)
KEYBITS, SIGMA, DEVICES, TRIES = 128, 0.25, 200, 50
key = lambda w: hashlib.sha256(np.packbits(w).tobytes()).hexdigest()[:16]

for n in (5, 9, 15, 25):
    errors = fails = 0
    for d in range(DEVICES):
        m = rng.normal(0, 1, KEYBITS * n)                  # the cells' fixed mismatch
        w = sram_read(m, SIGMA, rng)                       # enrollment reading
        s = rng.integers(0, 2, KEYBITS)                    # fresh random secret
        h = w ^ rep_encode(s, n)                           # helper data, stored in the clear
        for t in range(TRIES):
            w2 = sram_read(m, SIGMA, rng)                  # a later, noisy power-up
            errors += np.sum(w2 != w)
            w_back = h ^ rep_encode(rep_decode(w2 ^ h, n), n)
            fails += key(w_back) != key(w)
    total = DEVICES * TRIES
    print(f"n = {n:2d}: {KEYBITS * n:4d} cells, bit errors {errors / (total * KEYBITS * n):.1%}, "
          f"wrong keys {fails} of {total}")
```

```text id="fuzzy-out" output-of="fuzzy"
n =  5:  640 cells, bit errors 11.0%, wrong keys 7405 of 10000
n =  9: 1152 cells, bit errors 10.9%, wrong keys 1610 of 10000
n = 15: 1920 cells, bit errors 10.9%, wrong keys 76 of 10000
n = 25: 3200 cells, bit errors 11.0%, wrong keys 0 of 10000
```

With an 11% error rate the formula predicts failure rates of 0.764, 0.162 and 0.0086 for $n$ = 5, 9 and 15, close to the simulated 7405, 1610 and 76 in 10,000. Repetition alone needs 25 cells per key bit before no failure shows up in 10,000 tries, and products aim for one failure in a million or better. Real designs therefore use stronger codes. Suh and Devadas used a BCH(127, 64, 21) code, which corrects up to 10 errors in 127 bits and gave them a failure probability below $5 \times 10^{-11}$; Bösch and colleagues designed such key extractors for FPGAs from concatenated codes, a short repetition code followed by a stronger code such as a Reed-Muller or Golay code, which need far fewer PUF bits than repetition alone (CHES 2008).

**What the helper data gives away.** The helper data is public, so its leakage must be counted. With a repetition code, $h$ reveals for each block whether its bits are equal or opposite, that is $n - 1$ bits of every $n$; only the one bit $s_i$ per block stays secret. In general, the code-offset sketch with a code of length $n$ and $k$ message bits leaks at most $n - k$ bits of the reading, which is why Suh and Devadas generate $n = k + b$ bits to keep $k$ secret bits when the stored syndrome has $b$ bits. That count assumes every PUF bit is uniform and independent.

### When the bits are biased {#bias}

Koeberl, Li, Rajan and Wu pointed out the repetition-code pitfall (IEEE HOST 2014). Suppose each cell starts at 1 with probability 0.6. Then for a 15-bit block the helper data tells an attacker the block's pattern up to complement, and the more likely of the two complements is very probably the true reading. The attacker's best guess of $s_i$ is now right with probability 0.787 instead of one half. **Min-entropy** measures exactly this: a secret whose best single guess succeeds with probability $P$ has $-\log_2 P$ bits of min-entropy, so a fair bit has 1 bit and this block's secret has $-\log_2 0.787 = 0.346$. The [next chapter](/true-random-number-generators#min-entropy) compares it with Shannon entropy. A key built from 128 such blocks has about 44 bits of entropy instead of 128, although it is still 128 bits long. The defences are to measure the bias during evaluation and to debias the bits before the sketch (for example by pairing cells and keeping only `01` and `10` pairs), or to use a code with less redundancy per secret bit.

<Quiz id="q5" />

## Modelling attacks: learning an arbiter PUF {#modelling}

The additive delay model says that an arbiter PUF is a linear classifier in disguise. Rührmair, Sehnke, Sölter, Dror, Devadas and Schmidhuber turned that into an attack (ACM CCS 2010). Given a set of CRPs, they trained a model that predicts the PUF's responses to new challenges, and with logistic regression and evolution strategies they broke standard arbiter PUFs and ring-oscillator PUFs of any size, and XOR, lightweight and feed-forward arbiter PUFs up to a given size. The model is a digital clone: software that answers like the chip, copied as often as the attacker likes. The chip itself still cannot be copied, but its behaviour can now be reproduced in software.

**Threat model.** The attacker collects CRPs, by eavesdropping on authentication runs (every run reveals one new CRP, even when no challenge is ever reused), by stealing the database, or by querying a chip it holds for a while. It needs no lab equipment beyond what reads the chip's interface. The attack below uses [logistic regression](/logistic-regression-and-linear-classifiers) from scikit-learn on the parity features $\boldsymbol\Phi$, trains on noisy readings (weight noise 0.1), and tests on 10,000 new challenges against the noise-free responses.

```python title="lr_attack.py"
"""Logistic regression from scikit-learn learns simulated 64-stage arbiter PUFs from their CRPs (seed 2026)."""
import numpy as np
from sklearn.linear_model import LogisticRegression
from puf_model import ArbiterPUF, features

rng = np.random.default_rng(2026)
STAGES, NOISE, TEST, PUFS = 64, 0.1, 10_000, 5
Ctest = rng.integers(0, 2, (TEST, STAGES))
pufs = [ArbiterPUF(STAGES, rng, NOISE) for _ in range(PUFS)]
print(f"{PUFS} PUFs, {STAGES} stages, noisy training reads, tested on {TEST} new challenges")
for N in (100, 200, 400, 800, 1600, 3200, 6400):
    acc = []
    for puf in pufs:
        C = rng.integers(0, 2, (N, STAGES))
        model = LogisticRegression(max_iter=1000).fit(features(C), puf.eval(C, rng))
        acc.append(np.mean(model.predict(features(Ctest)) == puf.eval(Ctest)))
    print(f"{N:5d} CRPs: mean accuracy {np.mean(acc):.1%}, worst of {PUFS} {min(acc):.1%}")
```

```text id="lr-out" output-of="lr_attack"
5 PUFs, 64 stages, noisy training reads, tested on 10000 new challenges
  100 CRPs: mean accuracy 80.2%, worst of 5 78.8%
  200 CRPs: mean accuracy 87.3%, worst of 5 84.7%
  400 CRPs: mean accuracy 92.7%, worst of 5 91.3%
  800 CRPs: mean accuracy 95.6%, worst of 5 95.0%
 1600 CRPs: mean accuracy 97.2%, worst of 5 96.8%
 3200 CRPs: mean accuracy 98.1%, worst of 5 97.6%
 6400 CRPs: mean accuracy 98.7%, worst of 5 98.5%
```

With only 100 CRPs the model already predicts 80.2% of new responses. From 800 CRPs on, every one of the five PUFs is predicted with at least 95% accuracy, and 6400 CRPs give 98.7%. The training took a fraction of a second per PUF. The remaining errors come mostly from challenges whose delay difference is close to zero, which are the same challenges on which the chip itself is unreliable, so a verifier that accepts a few wrong bits cannot tell the model from the chip. A 64-stage arbiter PUF used directly for authentication is therefore safe only for as long as an attacker cannot collect a few hundred CRPs.

The feature map is the whole trick. On raw challenge bits the arbiter PUF looks complicated, because flipping one late challenge bit changes the sign of many terms at once; on $\boldsymbol\Phi$ it is a straight line. Ring-oscillator PUFs fall for a different reason: their responses are comparisons of hidden frequencies, and an attacker who can choose pairs recovers the order of $N$ oscillators with about $N \log_2 N$ comparisons, as a sorting algorithm would.

<Quiz id="q6" />

### XOR arbiter PUFs {#xor}

The standard countermeasure, already suggested by Suh and Devadas, is to run $k$ arbiter chains on the same challenge and XOR their responses. Each chain is linear, but the XOR is not: in terms of delays, the response is 1 when the product $\Delta^{(1)}\Delta^{(2)}\cdots\Delta^{(k)}$ is negative. Linear logistic regression on $\boldsymbol\Phi$ then does no better than guessing. Rührmair and colleagues instead fitted that product model directly, with one weight vector per chain, by minimising the same logistic loss. The program in the box below does that for $k$ = 1, 2 and 3 chains of 64 stages, from 4 random starts per point, averaged over 2 PUF instances.

<details><summary>Full program</summary>

```python title="xor_attack.py"
"""Logistic regression on the product model learns k-XOR arbiter PUFs (k = 1, 2, 3; 64 stages; seed 2026).

The model has one weight vector per chain; the predicted response is 1 when the product of the k delay differences
is negative. Training minimises the logistic loss with Adam from 4 random starts and keeps the start with the lowest
training loss. Training responses are noisy reads (noise 0.1); accuracy is measured against the noise-free
responses to 10,000 new challenges, averaged over 2 PUF instances per k. Linear algebra runs on one thread, which
keeps the many small matrix products fast and the run repeatable.
"""
import os
os.environ["OPENBLAS_NUM_THREADS"] = os.environ["OMP_NUM_THREADS"] = os.environ["MKL_NUM_THREADS"] = "1"
import numpy as np  # noqa: E402
from puf_model import XorArbiterPUF, features

rng = np.random.default_rng(2026)
STAGES, NOISE, TEST, PUFS, STARTS, STEPS = 64, 0.1, 10_000, 2, 4, 2000
SIZES = (250, 500, 1000, 2000, 4000, 8000, 16000)


def fit(phi, y, k):
    t, scale = 1.0 - 2.0 * y, np.sqrt(phi.shape[1])     # t = +1 for response 0, -1 for response 1
    W = rng.normal(0, 1, (k, phi.shape[1]))
    m, v = np.zeros_like(W), np.zeros_like(W)
    for it in range(1, STEPS + 1):
        D = phi @ W.T / scale
        g = -t / (1 + np.exp(np.clip(t * np.prod(D, axis=1), -50, 50))) / len(y)
        G = np.array([(g * np.prod(np.delete(D, l, axis=1), axis=1)) @ phi / scale for l in range(k)])
        m, v = 0.9 * m + 0.1 * G, 0.999 * v + 0.001 * G * G
        W -= 0.05 * (m / (1 - 0.9 ** it)) / (np.sqrt(v / (1 - 0.999 ** it)) + 1e-8)
    loss = np.mean(np.logaddexp(0, -t * np.prod(phi @ W.T / scale, axis=1)))
    return W, loss


Ctest = rng.integers(0, 2, (TEST, STAGES))
phit = features(Ctest)
results = {}
print(f"{STAGES} stages, noisy training reads (noise {NOISE}), {STARTS} starts, tested on {TEST} new challenges")
for k in (1, 2, 3):
    pufs = [XorArbiterPUF(STAGES, k, rng, NOISE) for _ in range(PUFS)]
    accs = []
    for N in SIZES:
        acc = []
        for puf in pufs:
            C = rng.integers(0, 2, (N, STAGES))
            phi, y = features(C), puf.eval(C, rng)
            W, _ = min((fit(phi, y, k) for _ in range(STARTS)), key=lambda r: r[1])
            acc.append(np.mean((np.prod(phit @ W.T, axis=1) < 0) == puf.eval(Ctest)))
        accs.append(float(np.mean(acc)))
        print(f"k = {k}, {N:5d} CRPs: mean accuracy {accs[-1]:.1%}")
    first = next((N for N, a in zip(SIZES, accs) if a >= 0.95), None)
    print(f"k = {k}: 95% first reached with {first} CRPs")
    results[k] = accs
```

```text id="xor-out" output-of="xor_attack"
64 stages, noisy training reads (noise 0.1), 4 starts, tested on 10000 new challenges
k = 1,   250 CRPs: mean accuracy 88.3%
k = 1,   500 CRPs: mean accuracy 93.2%
k = 1,  1000 CRPs: mean accuracy 96.3%
k = 1,  2000 CRPs: mean accuracy 97.6%
k = 1,  4000 CRPs: mean accuracy 98.5%
k = 1,  8000 CRPs: mean accuracy 98.9%
k = 1, 16000 CRPs: mean accuracy 99.3%
k = 1: 95% first reached with 1000 CRPs
k = 2,   250 CRPs: mean accuracy 51.9%
k = 2,   500 CRPs: mean accuracy 69.2%
k = 2,  1000 CRPs: mean accuracy 89.2%
k = 2,  2000 CRPs: mean accuracy 93.4%
k = 2,  4000 CRPs: mean accuracy 95.8%
k = 2,  8000 CRPs: mean accuracy 97.3%
k = 2, 16000 CRPs: mean accuracy 97.9%
k = 2: 95% first reached with 4000 CRPs
k = 3,   250 CRPs: mean accuracy 50.0%
k = 3,   500 CRPs: mean accuracy 50.8%
k = 3,  1000 CRPs: mean accuracy 50.1%
k = 3,  2000 CRPs: mean accuracy 71.7%
k = 3,  4000 CRPs: mean accuracy 93.0%
k = 3,  8000 CRPs: mean accuracy 95.0%
k = 3, 16000 CRPs: mean accuracy 96.3%
k = 3: 95% first reached with 8000 CRPs
```

</details>

![Accuracy against training CRPs on a log axis from 250 to 16000 for k = 1, 2 and 3. The k = 1 curve starts at 88.3% and passes 95% by 1000 CRPs. The k = 2 curve starts near 50% and passes 95% by 4000. The k = 3 curve stays near 50% up to 1000 CRPs, then climbs and reaches 95% at 8000.](figures/xor-accuracy.svg)

*Figure 6. Simulated modelling accuracy for k-XOR arbiter PUFs. Each extra chain moves the curve to the right.*

Each extra chain pushed the number of CRPs needed for 95% accuracy up, from 1000 for one chain to 4000 for two and 8000 for three, and the model needs a long flat start before it finds the right weights at all. Rührmair and colleagues found that this cost grows steeply with $k$, so XOR PUFs with enough chains resisted their attack.

**What XOR costs.** An XOR output flips whenever an odd number of chains flip. If each chain flips with probability $p$, the XOR flips with probability

$$
p_k = \frac{1 - (1 - 2p)^k}{2}.
$$

With the 4.5% intra-HD of one chain from the metrics run, four chains give $p_4 = 15.7\%$. Noisy training labels also slow the attack down, which is part of why the curves in Figure 6 are still below 100% at 16,000 CRPs. More chains mean more area, more power and, above all, a much noisier PUF, which a verifier or a fuzzy extractor must absorb. XOR raises the attacker's cost without removing the underlying linear structure.

> [!DEEPER] Going deeper
> **Reliability-based attacks.** In 2015 Becker showed that XOR does not help much against an attacker who can repeat each challenge and record how often its response flips (CHES 2015). A challenge is unreliable when one chain's delay difference is near zero, and that depends on one chain at a time. Fitting a single chain's weights so that its small $|\Delta|$ values match the unreliable challenges, with an evolution strategy, recovers the chains one by one, so the work grows roughly linearly in $k$ instead of steeply. Side-channel measurements of the arbiter or of the individual chains give the attacker similar per-chain information.
>
> **Defences that change the interface.** A **controlled PUF** wraps the PUF in logic that hashes the challenge before it reaches the circuit and hashes the response before it leaves, so an attacker never sees raw CRPs to train on. Limiting the CRPs per device, never repeating a challenge, and rate-limiting queries all shrink the training set. The most common choice in products is to give up the strong-PUF interface entirely: a weak PUF, usually SRAM, feeds a fuzzy extractor, and the resulting key is used with ordinary cryptography, so no response ever leaves the chip.
>
> **What a PUF key does not stop.** The key exists in registers while the chip runs, so it is exposed to the same power, electromagnetic and fault attacks as any key in use, and the decoder of the fuzzy extractor, which handles secret-dependent data, needs the same protection as a cipher. A PUF protects the key at rest.

<Quiz id="q7" />

<Quiz id="q8" />

## A last exercise: sizing a key generator {#last-exercise}

**Problem.** A designer wants a 128-bit key from an SRAM PUF whose cells flip with probability $p = 0.1$ in the worst case, using only a repetition code of odd length $n$ and a hash. The key may fail to reproduce at most once in 100 power-ups. What is the smallest $n$, and how many SRAM cells does the key need?

> [!SOLUTION] Show solution
>
> 1. The key fails if any of its 128 blocks fails, so the block failure probability must satisfy
>
>    $$
>    1 - (1 - P_{\text{block}})^{128} \le 0.01,
>    $$
>
>    that is $P_{\text{block}} \le 7.85 \times 10^{-5}$.
>
> 2. Evaluate $P_{\text{block}} = \sum_{i \ge (n+1)/2} \binom{n}{i} 0.1^i\, 0.9^{n-i}$ for odd $n$:
>
>    $$
>    \begin{aligned}
>    n = 11:&\quad 2.96 \times 10^{-4},\\
>    n = 13:&\quad 9.93 \times 10^{-5},\\
>    n = 15:&\quad 3.36 \times 10^{-5}.
>    \end{aligned}
>    $$
>
> 3. The smallest length that meets the bound is $n = 15$, which gives a key failure probability of $1 - (1 - 3.36 \times 10^{-5})^{128} = 0.0043$.
>
> 4. The key needs $128 \times 15 = 1920$ cells, which is 240 bytes of SRAM, and the helper data is equally long. If the cells are unbiased and independent, the helper data leaves 1 secret bit per block, so the key carries the full 128 bits; any bias lowers that, as the [biased-bit example](#bias) showed.

The next chapter, [true random number generators](/true-random-number-generators), starts from the noisy cells and jittery oscillators that this chapter worked to suppress, and turns that noise into random bits.

## Sources {#sources}

- Pappu, Recht, Taylor and Gershenfeld, "Physical One-Way Functions", Science, 2002.
- Gassend, Clarke, van Dijk and Devadas, "Silicon Physical Random Functions", ACM CCS 2002.
- Lim, Lee, Gassend, Suh, van Dijk and Devadas, "Extracting Secret Keys From Integrated Circuits", IEEE Transactions on VLSI Systems, 2005.
- Suh and Devadas, "Physical Unclonable Functions for Device Authentication and Secret Key Generation", DAC 2007.
- Guajardo, Kumar, Schrijen and Tuyls, "FPGA Intrinsic PUFs and Their Use for IP Protection", CHES 2007.
- Holcomb, Burleson and Fu, "Power-Up SRAM State as an Identifying Fingerprint and Source of True Random Numbers", IEEE Transactions on Computers, 2009.
- Dodis, Reyzin and Smith, "Fuzzy Extractors: How to Generate Strong Keys from Biometrics and Other Noisy Data", EUROCRYPT 2004.
- Bösch, Guajardo, Sadeghi, Shokrollahi and Tuyls, "Efficient Helper Data Key Extractor on FPGAs", CHES 2008.
- Koeberl, Li, Rajan and Wu, "Entropy Loss in PUF-Based Key Generation Schemes: The Repetition Code Pitfall", IEEE HOST 2014.
- Rührmair, Sehnke, Sölter, Dror, Devadas and Schmidhuber, "Modeling Attacks on Physical Unclonable Functions", ACM CCS 2010.
- Becker, "The Gap Between Promise and Reality: On the Insecurity of XOR Arbiter PUFs", CHES 2015.
- Maes, *Physically Unclonable Functions: Constructions, Properties and Applications*, Springer, 2013.
