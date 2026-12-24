---
title: "Differential Power Analysis: Difference of Means on the AES S-box"
slug: "differential-power-analysis"
date: "2026-12-24"
updated: "2026-12-24"
description: "Differential power analysis splits many power traces into two groups by one predicted bit of an S-box output and subtracts the group averages; only the correct key guess leaves a clear spike. This chapter builds the attack by hand and on simulated AES traces, explains ghost peaks, counts the traces it needs and shows what stops it."
tags: [hardware-security, side-channels, power-analysis, dpa, difference-of-means, aes, selection-function]
series: "hardware-security"
series_order: 109
teaches: [hws-dpa-difference-of-means, hws-selection-function, hws-ghost-peaks]
mentions: [hws-aes-first-round-intermediate, hws-hw-and-hd-models]
prerequisites: [simple-power-analysis]
merged_from: []
---

[Simple power analysis](/simple-power-analysis#one-trace) reads a secret from the shape of a single trace, which works when the key decides which operation runs. A block cipher such as AES runs the same operations for every key, so its traces look the same to the eye. The key still changes the data that the circuits handle, and the power drawn depends weakly on that data. The effect is far smaller than the noise in one trace, but it is systematic, and averaging many traces brings it out.

Kocher, Jaffe and Jun described this attack in 1999 (CRYPTO) and called it differential power analysis (DPA). The attacker guesses a small piece of the key, uses the guess to predict one bit of an intermediate value for every recorded encryption, splits the traces into two groups by that bit and subtracts the average of one group from the average of the other. Only the correct guess splits the traces in a way that matches what the device really computed, and only its difference shows a spike.

This chapter builds the attack on the first round of AES: by hand on eight traces, then on 5000 simulated traces for all 256 guesses of one key byte. It then explains why some wrong guesses also produce peaks, counts how many traces the attack needs, and ends with the defences and what they cost. All traces are simulated from a stated leakage model; no real device is measured.

**Prerequisites:** [Simple power analysis](/simple-power-analysis) for the step from one trace to many, [why power depends on data](/why-power-leaks#hw-hd) for the Hamming weight model, and [the first-round intermediate of AES](/aes-inside-out#first-round) for the byte this chapter attacks.

## The attacker and the target byte {#target}

The attacker holds the device, or a copy of it with the same key, and can make it encrypt many times. For each encryption the attacker records one power trace, a list of samples $t[j]$ taken at fixed intervals while the cipher runs, and the plaintext that went in. The key stays fixed and secret. This is the threat model of a smart card, a payment terminal or a microcontroller in someone else's hands.

In the first round of AES, byte $i$ of the state is the plaintext byte XORed with the key byte and then passed through the S-box:

$$
v = S(p \oplus k).
$$

The attacker knows $p$ and does not know $k$. A guess $g$ for $k$ gives a prediction $S(p \oplus g)$ for every trace. The attack works on one key byte at a time, so it needs to try only 256 guesses per byte instead of searching a 128-bit key directly: $16 \times 256 = 4096$ guesses cover the whole AES-128 key, against $2^{128}$ for a brute-force search. This divide and conquer is what makes power analysis practical.

The simulated device in this chapter follows the [Hamming weight model](/why-power-leaks#hw-hd): at the moment the device handles $v$, the sample is

$$
t = a \cdot \mathrm{HW}(v) + w,
$$

where $\mathrm{HW}(v)$ is the number of 1 bits in $v$, $a$ is the extra power one 1 bit costs, and $w$ is noise from the measurement and from other activity on the chip. The attack described here does not need to know $a$ or the model in detail. It only needs one bit of $v$ to change the power by some amount on average.

## The selection function and the difference of means {#selection}

> [!DEFINITION] Selection function
> A selection function $b_g(p)$ takes the known input of one encryption and a key guess $g$ and returns a predicted bit of an intermediate value. In this chapter it is bit 0 of the S-box output: $b_g(p) = $ bit 0 of $S(p \oplus g)$.

For each guess $g$, the selection function splits the $N$ traces into a group of $N_1$ traces with $b_g = 1$ and a group of $N_0$ traces with $b_g = 0$. The **difference of means** at sample $j$ is the average of the first group minus the average of the second:

$$
D_g[j] = \frac{1}{N_1} \sum_{b_g = 1} t_n[j] \;-\; \frac{1}{N_0} \sum_{b_g = 0} t_n[j].
$$

The attacker computes $D_g$ at every sample for every guess, 256 difference traces in all, and picks the guess whose difference trace has the tallest spike. Figure 1 shows the split for one guess on a small example.

![Eight trace samples, one box each, with values 6.3, 3.8, 5.1, 2.7, 4.2, 2.6, 4.4 and 4.9. Under the guess 0x2b the selection function predicts bit 1 for the traces with values 6.3, 3.8, 4.4 and 4.9, which go to the left group with mean 4.85, and bit 0 for 5.1, 2.7, 4.2 and 2.6, which go to the right group with mean 3.65. The difference of the two means is 4.85 − 3.65 = 1.20.](figures/partition.svg)

*Figure 1. One guess, one split. The selection function sends each trace to a group, and the attack subtracts the group averages.*

**The correct guess.** When $g = k$, the predicted bit is the bit the device really computed. Every trace in the first group has bit 0 of $v$ equal to 1, and every trace in the second has it equal to 0. The S-box is a permutation, so for uniformly random plaintexts $v$ is uniformly random too, and the other seven bits are 1 half of the time in both groups. The expected weight is therefore $1 + 7/2 = 4.5$ in the first group and $7/2 = 3.5$ in the second, and

$$
\begin{aligned}
\mathbb{E}\,D_k &= a\,(4.5 - 3.5) = a .
\end{aligned}
$$

At the sample where the device handles $v$, the difference converges to the power of one bit. At samples where the device handles data unrelated to $v$, the difference converges to 0; a real device usually handles $v$, or values that depend on it, at several samples, and each of them can show a spike.

**A wrong guess.** When $g \ne k$, the predicted bit agrees with the true bit for about half of the traces. Each group then holds a mixture of both true values in nearly equal parts, and the two averages approach each other. Kocher, Jaffe and Jun gave this argument for their attack on DES. The same section of their paper adds, in parentheses, that the difference may not be completely flat for a wrong guess. That remark is the subject of the [section on ghost peaks](#ghosts).

**The noise.** Each mean averages about $N/2$ samples, so its noise falls as $1/\sqrt{N}$, the same gain as [averaging repeated traces](/power-measurement-setups#averaging). If a sample has standard deviation $\sigma_t$ across traces and the groups have equal size, the difference has standard deviation

$$
\sigma_D = \sigma_t \sqrt{\frac{1}{N_1} + \frac{1}{N_0}} = \frac{2\,\sigma_t}{\sqrt N}.
$$

The signal $a$ stays fixed while $\sigma_D$ shrinks, so with enough traces the correct guess stands out, however small $a$ is compared with the noise in one trace. Anything that adds variance to the sample raises $\sigma_t$: thermal and electromagnetic noise, the activity of the rest of the chip, quantisation, and above all [traces that are not aligned in time](/power-measurement-setups#misalignment), which smear the leak over several samples.

<Quiz id="q1" />

## Eight traces by hand {#by-hand}

The target is the first byte of the example key in the AES standard, $k = \mathtt{0x2b}$. Eight encryptions use eight plaintext bytes, and each trace contributes one sample: the Hamming weight of $v$ plus a chosen noise value between $-0.4$ and $+0.4$, so the gain is $a = 1$. The program below builds the samples and the split for the true key and for the wrong guess $\mathtt{0x2a}$, and then tries all 256 guesses.

```python title="dom_by_hand.py"
import numpy as np
from leakage import SBOX, HW

KEY = 0x2B                                    # first byte of the FIPS 197 example key
pts = np.array([0x78, 0x2B, 0x24, 0xD4, 0x1E, 0x77, 0x7D, 0x99])
noise = np.array([0.3, -0.2, 0.1, -0.3, 0.2, -0.4, 0.4, -0.1])
t = HW[SBOX[pts ^ KEY]] + noise               # one sample per trace: HW(v) plus noise

def split(g):                                 # selection function: bit 0 of S(p ^ g)
    b = (SBOX[pts ^ g] & 1) == 1
    return b, (t[b].mean() - t[~b].mean() if b.any() and not b.all() else np.nan)

print("   p     v  HW    t")
for p, x in zip(pts, t):
    print(f"0x{p:02x}  0x{SBOX[p ^ KEY]:02x}   {HW[SBOX[p ^ KEY]]}  {x:.1f}")
for g in (0x2B, 0x2A):
    b, d = split(g)
    print(f"guess 0x{g:02x}: bits {''.join(str(int(c)) for c in b)}, "
          f"{t[b].mean():.2f} - {t[~b].mean():.2f} = {d:+.2f}")
D = np.array([split(g)[1] for g in range(256)])
print("guesses with an empty group:", int(np.isnan(D).sum()))
A = np.round(abs(np.nan_to_num(D)), 9)        # rounded, so equal values compare equal
print("wrong guesses above / equal to 0x2b:", int((A > A[KEY]).sum()), "/", int((A == A[KEY]).sum()) - 1)
g = int(A.argmax())
print(f"largest |D|: guess 0x{g:02x}, D = {D[g]:+.2f}")
```

```text id="dom-hand-out" output-of="dom_by_hand"
   p     v  HW    t
0x78  0xed   6  6.3
0x2b  0x63   4  3.8
0x24  0x76   5  5.1
0xd4  0x16   3  2.7
0x1e  0x96   4  4.2
0x77  0x4a   3  2.6
0x7d  0xb1   4  4.4
0x99  0x37   5  4.9
guess 0x2b: bits 11000011, 4.85 - 3.65 = +1.20
guess 0x2a: bits 00110011, 4.28 - 4.23 = +0.05
guesses with an empty group: 3
wrong guesses above / equal to 0x2b: 67 / 4
largest |D|: guess 0x46, D = -2.13
```

The bits printed for each guess are $b_g$ for the eight traces in order. For the true key the first group holds the traces with $v$ equal to $\mathtt{0xed}$, $\mathtt{0x63}$, $\mathtt{0xb1}$ and $\mathtt{0x37}$, all with bit 0 equal to 1. Its mean is 4.85, the other group's is 3.65, and the difference is $+1.20$, close to the gain of 1. The wrong guess $\mathtt{0x2a}$ mixes the traces, and its difference is only $+0.05$.

Eight traces are far too few to stop there. Three guesses predict the same bit for all eight traces, so one of their groups is empty and $D$ is undefined. Of the remaining wrong guesses, 67 give a difference larger in magnitude than the true key's and 4 tie with it. The largest is $-2.13$, for the guess $\mathtt{0x46}$. With so few traces the split of a wrong guess can still separate high samples from low ones by chance. The attack needs enough traces for these chance differences to fall well below the gain.

<Quiz id="q2" />

## The attack on 5000 simulated traces {#attack}

The simulated device uses the leakage model of the first section. Each trace has 20 samples. At sample 8 the device handles $v = S(p \oplus \mathtt{0x2b})$, and the sample is $\mathrm{HW}(v)$ plus Gaussian noise with standard deviation $\sigma = 4$. Every other sample is the Hamming weight of an unrelated random byte plus the same noise. The gain is 1, plaintexts are uniformly random, and the random generator has a fixed seed, so each run produces the same traces. The noise is four times the effect of one bit, so a single trace says almost nothing.

The `leakage` module holds the S-box, the simulator and the attack. The selection function and the difference of means are these two functions:

```python id="dom-core"
def select(pts, g, bit=0):
    """The selection function: bit `bit` of S(p ^ g) for every trace (0 or 1)."""
    return (SBOX[pts ^ g] >> bit) & 1


def dom(pts, T, bit=0):
    """Difference of means for all 256 guesses: a 256 x samples array.
    Row g is the mean of the traces with predicted bit 1 minus the mean of those with bit 0."""
    D = np.full((256, T.shape[1]), np.nan)
    for g in range(256):
        b = select(pts, g, bit) == 1
        if b.any() and not b.all():
            D[g] = T[b].mean(axis=0) - T[~b].mean(axis=0)
    return D
```

<details><summary>Full program</summary>

```python title="leakage.py" id="leakage-full"
"""AES S-box, Hamming weights, simulated power traces and difference of means (numpy)."""
import numpy as np


def _sbox():
    """The AES S-box from its definition: inverse in GF(2^8), then the affine map."""
    def mul(a, b):
        r = 0
        while b:
            if b & 1:
                r ^= a
            a = ((a << 1) ^ 0x11B) if a & 0x80 else a << 1
            b >>= 1
        return r
    inv = [0] + [next(y for y in range(1, 256) if mul(x, y) == 1) for x in range(1, 256)]
    rot = lambda v, s: ((v << s) | (v >> (8 - s))) & 0xFF
    return [b ^ rot(b, 1) ^ rot(b, 2) ^ rot(b, 3) ^ rot(b, 4) ^ 0x63 for b in inv]


SBOX = np.array(_sbox())
HW = np.array([bin(v).count("1") for v in range(256)])
assert SBOX[0x00] == 0x63 and SBOX[0x53] == 0xED     # two entries of the FIPS 197 table


def simulate(n, key, sigma, rng, samples=20, leak_at=8):
    """n traces: every sample is the HW of some byte plus Gaussian noise;
    sample leak_at carries HW(S(p ^ key)), the others carry unrelated random bytes."""
    pts = rng.integers(0, 256, n)
    traces = HW[rng.integers(0, 256, (n, samples))].astype(float)
    traces[:, leak_at] = HW[SBOX[pts ^ key]]
    traces += rng.normal(0.0, sigma, (n, samples))
    return pts, traces


def select(pts, g, bit=0):
    """The selection function: bit `bit` of S(p ^ g) for every trace (0 or 1)."""
    return (SBOX[pts ^ g] >> bit) & 1


def dom(pts, T, bit=0):
    """Difference of means for all 256 guesses: a 256 x samples array.
    Row g is the mean of the traces with predicted bit 1 minus the mean of those with bit 0."""
    D = np.full((256, T.shape[1]), np.nan)
    for g in range(256):
        b = select(pts, g, bit) == 1
        if b.any() and not b.all():
            D[g] = T[b].mean(axis=0) - T[~b].mean(axis=0)
    return D


def rank(D, key):
    """Rank of the true key when guesses are sorted by their largest |D| over time (1 = first)."""
    peak = np.nanmax(np.abs(D), axis=1)
    return int((peak > peak[key]).sum()) + 1
```

</details>

The S-box is computed from its definition, the inverse in the field with 256 elements followed by an affine map, and checked against two entries of the table in the AES standard. The attack program simulates the traces, computes all 256 difference traces and lists the five guesses with the tallest peaks:

```python title="dpa_attack.py"
import numpy as np
from leakage import simulate, dom

rng = np.random.default_rng(1999)             # fixed seed
KEY, SIGMA, N = 0x2B, 4.0, 5000
pts, T = simulate(N, KEY, SIGMA, rng)         # 5000 traces of 20 samples, leak at sample 8

D = dom(pts, T)                               # 256 guesses x 20 samples
peak = np.abs(D).max(axis=1)                  # each guess's tallest |D| over time
when = np.abs(D).argmax(axis=1)
order = np.argsort(-peak)

print("rank  guess  peak |D|  at sample")
for r, g in enumerate(order[:5], 1):
    print(f"{r:4d}   0x{g:02x}    {peak[g]:.3f}   {when[g]:5d}")
print(f"true key 0x{KEY:02x}: D at sample 8 = {D[KEY, 8]:+.3f}")
others = np.delete(np.abs(D[KEY]), 8)
print(f"true key, other samples: largest |D| = {others.max():.3f}")
wrong = np.delete(np.abs(D), KEY, axis=0)
print(f"wrong guesses: mean |D| = {wrong.mean():.3f}, largest = {wrong.max():.3f}")
```

```text id="attack-out" output-of="dpa_attack"
rank  guess  peak |D|  at sample
   1   0x2b    1.116       8
   2   0xb2    0.775       8
   3   0x40    0.661       8
   4   0x43    0.589       8
   5   0xec    0.533       8
true key 0x2b: D at sample 8 = +1.116
true key, other samples: largest |D| = 0.232
wrong guesses: mean |D| = 0.100, largest = 0.775
```

The true key ranks first, with $D = +1.116$ at sample 8. The difference expected in the limit is the gain, 1, and the excess is noise: every sample here has variance $2 + 16 = 18$ ([the weight of a uniform byte](/side-channel-fundamentals#snr) has variance 2, the noise 16), so $\sigma_D = 2\sqrt{18/5000} \approx 0.120$, and the true key's peak lies about one standard deviation above its limit. At its other 19 samples the true key's difference stays below 0.232. Across all wrong guesses the average $|D|$ is 0.100, close to the $\sigma_D\sqrt{2/\pi} \approx 0.096$ expected for pure noise.

Figure 2 draws all 256 difference traces. They form a grey band, the true key rises out of it at sample 8, and so does the runner-up.

![Difference of means D against sample index 0 to 19 for 5000 simulated traces. The 254 other wrong guesses are thin grey lines within plus or minus 0.66. The true key 0x2b (red) is flat except for a spike of +1.12 at sample 8. The runner-up 0xb2 (dark grey) reaches −0.78 at the same sample: a ghost peak.](figures/dom-traces.svg)

*Figure 2. One line per key guess. The leak appears only at the sample where the device handles the target byte.*

The runner-up $\mathtt{0xb2}$ peaks at 0.775, far above the noise level of about 0.1, and all of the top five peak at sample 8, the sample where the device handles $v$. Noise alone would put the largest wrong peaks at random samples. The S-box itself causes these peaks, as the next section shows.

**Computing the difference with running sums.** The attacker does not need to store the traces. For each guess and sample it is enough to keep the sum of the traces with $b_g = 1$ and the count $N_1$, plus the sum of all traces. Kocher, Jaffe and Jun wrote the difference in this form: when the groups have nearly equal size, $D_g[j]$ is about twice the difference between the mean of the first group and the mean of all traces. The work is one addition per trace, guess and sample, $5000 \times 256 \times 20 = 25{,}600{,}000$ for this attack.

**The original attack on DES.** Kocher, Jaffe and Jun attacked the last round of DES, the standard block cipher before AES, using known ciphertexts. DES splits a 64-bit block into a left and a right half of 32 bits. In each of its 16 rounds, eight S-boxes each take 6 bits of the right half mixed with 6 bits of the round key, and their 32 output bits are XORed into the left half. The ciphertext reveals the right half that entered the last round, so a 6-bit guess for one S-box, one of 64, predicts four bits of the left half at the start of the 16th round, and their selection function used one of those bits. The four output bits of each S-box gave four selection functions, and a correct guess had to show spikes for all four, which confirmed it. The eight guesses together give the 48-bit round key, and the remaining 8 bits of the 56-bit key fall to an exhaustive search of 256 candidates. Their published difference traces, from a known-plaintext attack on another smart card, used 1000 traces. In a separate measurement of a single bit with 10,000 traces, the effect of the bit was about 40 µA, several times smaller than the standard deviation of the power at that point, and the parts of the difference trace not correlated with the bit were more than an order of magnitude closer to zero. They also note that the attack needs no knowledge of the plaintext when the ciphertext is known, and that it works on decryption as well.

**Which intermediate to target.** Any value that depends on the known data and on a few key bits will do. The first-round S-box output needs the plaintext. With the ciphertext instead, the attacker targets the last round of AES: a guess for one byte of the last round key gives $S^{-1}(c \oplus g)$, the value that entered the last S-box. Hardware implementations that keep the state in a register leak mainly when that register changes, so for them the attacker predicts a bit that flips between two consecutive round states, which follows the [Hamming distance model](/why-power-leaks#which-model). In both cases the attack is the same difference of means, computed with a different selection function.

<Quiz id="q3" />

## Ghost peaks {#ghosts}

A wrong guess $g$ predicts the bit $b_g(p)$, bit 0 of $S(p \oplus g)$, while the device leaks the weight of $S(p \oplus k)$. Both are functions of the same unknown $x = p \oplus k$, since $p \oplus g = x \oplus (g \oplus k)$. As the number of traces grows, every value of $x$ appears equally often, so the difference of means converges to an exact number that can be computed by going through all 256 values of $x$ once:

$$
\begin{aligned}
D_g^{\infty} = {} & \operatorname{mean}_{x:\, b = 1} \mathrm{HW}(S(x))\\
& - \operatorname{mean}_{x:\, b = 0} \mathrm{HW}(S(x)),
\end{aligned}
$$

where $b$ is bit 0 of $S(x \oplus g \oplus k)$. For the correct guess this is 1. For a wrong guess it measures how strongly bit 0 of one S-box output predicts the weight of another output, a dependence that is small but rarely zero. Those nonzero limits are **ghost peaks**: peaks of wrong guesses that do not shrink with more traces.

<details><summary>Full program</summary>

```python title="ghosts.py"
import numpy as np
from leakage import SBOX, HW

x = np.arange(256)                            # every value of p ^ k, each once

def limit(key, g, bit=0, leak=HW):
    """D for guess g with infinitely many traces and no noise (gain 1)."""
    b = (SBOX[x ^ key ^ g] >> bit) & 1        # predicted bit
    t = leak[SBOX[x]]                         # what the device leaks
    return t[b == 1].mean() - t[b == 0].mean()

L = np.array([limit(0x2B, g) for g in range(256)])
top = np.argsort(-abs(L))[:5]
print("guess  g^k   limit of D")
for g in top:
    print(f" 0x{g:02x}  0x{g ^ 0x2B:02x}   {L[g]:+.4f}")
print("wrong guesses with limit 0:", int((L == 0).sum()))
print("mean |limit| of wrong guesses:", f"{np.delete(abs(L), 0x2B).mean():.4f}")
same = all(limit(k, k ^ d) == L[0x2B ^ d] for k in (0x00, 0x9C) for d in range(256))
print("same limits by g ^ k for keys 0x00 and 0x9c:", same)
worst = [np.delete(abs(np.array([limit(0x2B, g, b) for g in range(256)])), 0x2B).max() for b in range(8)]
print("worst ghost per selected bit:", " ".join(f"{w:.4f}" for w in worst))
def limit_pre(g):                             # select on bit 0 of p ^ g; the device leaks HW(p ^ k)
    b = (x ^ 0x2B ^ g) & 1
    return HW[x][b == 1].mean() - HW[x][b == 0].mean()
pre = [int(limit_pre(g)) for g in range(256)]
print("before the S-box: +1 for", pre.count(1), "guesses, -1 for", pre.count(-1))
```

</details>

```text id="ghosts-out" output-of="ghosts"
guess  g^k   limit of D
 0x2b  0x00   +1.0000
 0x40  0x6b   +0.5156
 0x96  0xbd   -0.5156
 0xb2  0x99   -0.4688
 0xc7  0xec   +0.4531
wrong guesses with limit 0: 13
mean |limit| of wrong guesses: 0.1472
same limits by g ^ k for keys 0x00 and 0x9c: True
worst ghost per selected bit: 0.5156 0.4844 0.6094 0.5469 0.4375 0.4688 0.4062 0.5000
before the S-box: +1 for 128 guesses, -1 for 128
```

The tallest ghost, for $g = \mathtt{0x40}$, converges to $+0.5156$, a little more than half of the true key's spike. The runner-up of the attack, $\mathtt{0xb2}$, has a limit of $-0.4688$; with noise it reached $-0.775$. Only 13 wrong guesses have a limit of exactly 0, and the average magnitude of the 255 limits is 0.1472. Figure 3 compares the measured peaks at sample 8 with these limits.

![Bars: |D| at sample 8 for each of the 256 guesses after 5000 simulated traces. Dots: the exact limit |D| for infinitely many traces. The true key 0x2b reaches 1 in the limit and 1.12 in the simulation. The tallest exact ghosts reach 0.52, and 13 wrong guesses have a limit of exactly 0.](figures/peak-per-guess.svg)

*Figure 3. The measured peak of each guess scatters around its exact limit. The ghosts are part of the limit, so more traces do not remove them.*

Three consequences follow.

**The ghosts depend only on $g \oplus k$.** The limit is a property of the S-box, of the selected bit and of the leakage model, here the Hamming weight. The program checks that the keys $\mathtt{0x00}$ and $\mathtt{0x9c}$ produce the same limits once the guesses are relabelled by $g \oplus k$. An attacker who trusts the leakage model can therefore compute the whole ghost pattern in advance and compare the measured row of 256 peaks with the pattern expected for each candidate key, which uses the ghosts as extra evidence instead of treating them as noise.

**The selected bit matters.** The worst ghost changes with the bit: 0.4062 for bit 6 and 0.6094 for bit 2. The gap between the true spike and the worst ghost is $1 - 0.4062 = 0.5938$ for bit 6 and $1 - 0.6094 = 0.3906$ for bit 2, so bit 6 separates the true key much better. As with the four bits per S-box in the DES attack, a guess that peaks for all eight selection bits is far more convincing than one that peaks for a single bit.

**The S-box is what makes the guesses distinguishable.** Suppose the attacker selected on bit 0 of $p \oplus g$ while the device leaked $\mathrm{HW}(p \oplus k)$. The predicted bit then equals the true bit 0 when $g$ and $k$ agree in bit 0 and its complement when they differ, whatever the other seven bits are. The last line of the output shows the result: 128 guesses converge to $+1$ and the other 128 to $-1$. All 256 guesses peak equally high, and the attack learns one bit of the key. The S-box is nonlinear, so a wrong guess scrambles the prediction instead of flipping it, and that is why power attacks target S-box outputs.

<Quiz id="q4" />

## How many traces the attack needs {#traces}

The program below takes the 5000 traces of the attack and attacks their first $N$ traces for several values of $N$. It prints the rank of the true key (1 means it has the tallest peak), its peak, the tallest wrong peak and the noise level $\sigma_D = 2\sqrt{18/N}$. A single campaign can be lucky or unlucky, so the program then repeats the whole attack 200 times for each $N$ with fresh traces and counts how often the true key comes strictly first.

<details><summary>Full program</summary>

```python title="traces_needed.py"
import numpy as np
from leakage import simulate, dom, rank

KEY, SIGMA = 0x2B, 4.0
NS = (300, 500, 1000, 2000, 3000, 5000)

# One campaign of 5000 traces, attacked with its first N traces.
pts, T = simulate(5000, KEY, SIGMA, np.random.default_rng(1999))     # the traces of the attack above
print("    N  rank  true |D|  best wrong |D|  2 sqrt(18/N)")
for n in NS:
    D = np.abs(dom(pts[:n], T[:n]))
    peak = D.max(axis=1)
    print(f"{n:5d}  {rank(D, KEY):4d}  {peak[KEY]:8.3f}  {np.delete(peak, KEY).max():14.3f}"
          f"  {2 * np.sqrt(18 / n):12.3f}")

curve = []                                    # rank every 50 traces, for the figure
for n in range(50, 5001, 50):
    curve.append((n, rank(dom(pts[:n], T[:n]), KEY)))
print("rank 1 at every N from", max(n for n, r in curve if r > 1) + 50, "on (steps of 50)")

# 200 independent campaigns per N: how often is the true key strictly first?
rng = np.random.default_rng(2000)
print("    N  success")
success = []
for n in NS:
    wins = 0
    for _ in range(200):
        p, t = simulate(n, KEY, SIGMA, rng)
        peak = np.abs(dom(p, t)).max(axis=1)
        wins += peak.argmax() == KEY and (peak == peak.max()).sum() == 1
    success.append((n, 100 * wins / 200))
    print(f"{n:5d}  {100 * wins / 200:6.1f}%")
```

</details>

```text id="traces-out" output-of="traces_needed"
    N  rank  true |D|  best wrong |D|  2 sqrt(18/N)
  300   119     1.055           1.909         0.490
  500   128     0.812           1.490         0.379
 1000    27     0.781           1.024         0.268
 2000     1     1.058           0.737         0.190
 3000     1     1.237           0.762         0.155
 5000     1     1.116           0.775         0.120
rank 1 at every N from 1550 on (steps of 50)
    N  success
  300     2.5%
  500    10.0%
 1000    43.0%
 2000    88.5%
 3000    97.0%
 5000    99.5%
```

With 300 or 500 traces the true key is lost among the wrong guesses, ranked 119 and 128. At 1000 it has climbed to 27, and from 1550 traces on it stays first at every step of 50. The success rate over 200 independent attacks rises from 2.5% at 300 traces through 43.0% at 1000 to 97.0% at 3000 and 99.5% at 5000. Figure 4 shows both curves.

![Left: rank of the true key 0x2b (log scale, 1 is best) when the first N of 5000 simulated traces are used, N from 50 to 5000 in steps of 50; the rank settles at 1 from N = 1550. Right: percentage of 200 independent simulated attacks that put the true key first, rising from 2.5% at 300 traces to 99.5% at 5000.](figures/rank-vs-n.svg)

*Figure 4. Rank in one campaign and success rate over many. The rank curve of a single campaign is noisy; the success rate is the reliable measure.*

**A rough rule.** The true key wins once its spike clears the tallest ghost by a few noise standard deviations. With a gap of $1 - 0.5156 = 0.4844$ and a margin of three standard deviations,

$$
\begin{aligned}
3 \cdot \frac{2\sigma_t}{\sqrt N} &= 0.4844,\\
N &= \left(\frac{6\sqrt{18}}{0.4844}\right)^2 \approx 2762 .
\end{aligned}
$$

The simulation reaches 88.5% at 2000 traces and 97.0% at 3000, in line with the rule. The rule ignores the noise on the ghost itself and the many other guesses that could rise by chance, so it is an estimate of the order of magnitude. The [chapter on success rates](/success-rate-key-rank-and-trace-counts#formula) turns it into a proper formula with a confidence level. Attacks that first characterise the device need far fewer traces: Kocher, Jaffe and Jun reported that a variant they called automated template DPA finds DES keys with fewer than 15 traces from most smart cards, and [template attacks](/template-and-profiled-attacks#phases) develop that idea.

The rule shows what the defender controls. The number of traces grows as $\sigma_t^2/\varepsilon^2$, where $\varepsilon$ is the gap the attacker must detect. Doubling the noise's standard deviation from 4 to 8 raises $\sigma_t^2$ from 18 to $2 + 64 = 66$, so the attack needs about 3.7 times as many traces. Halving the leakage of one bit has a similar effect.

**Significance instead of size.** Different samples of a real trace have different noise, and a large difference at a noisy sample may mean less than a small one at a quiet sample. Kocher, Jaffe and Jun suggested correcting for the measurement variance, so that each difference is judged by its significance. The usual way is to divide by the estimated standard error, which gives [Welch's $t$ statistic](/testing-for-timing-leaks-welch-and-dudect#welch),

$$
t_g[j] = \frac{D_g[j]}{\sqrt{s_1^2/N_1 + s_0^2/N_0}} ,
$$

where $s_1^2$ and $s_0^2$ are the sample variances of the two groups. For the true key above, $t \approx 1.116 / 0.120 \approx 9.3$. Coron, Kocher and Naccache introduced leakage detection tests of this kind in 2000 (Financial Cryptography). The same statistic, applied to fixed and random inputs instead of a key guess, is the basis of [leakage assessment](/leakage-assessment-tvla#fixed-random).

> [!DEEPER] Going deeper
> A selection function can use several bits. Splitting the traces into $\mathrm{HW}(v) \ge 5$ and $\mathrm{HW}(v) \le 3$ and dropping the weight-4 traces keeps 186 of every 256 traces. The limit of the correct difference grows from 1 to $512/93 - (8 - 512/93) \approx 3.011$, three times the single-bit spike, while the noise grows only because fewer traces are averaged. Kocher, Jaffe and Jun warned that multi-bit selection functions give larger peaks but do not necessarily give a better signal-to-noise ratio. Under the Hamming weight model they do: the ratio of spike to $\sigma_D$ improves by a factor of about 2.7, so against noise alone about 7 times fewer traces are needed; its worst ghost is also smaller relative to the spike, so the saving by the rough rule is larger still. Using every bit with its predicted weight is [correlation power analysis](/correlation-power-analysis#cpa-vs-dom), the next chapter's subject.

<Quiz id="q5" />

## What stops DPA, and what it costs {#defences}

**How a defence is evaluated.** A designer claims resistance to DPA by attacking the protected design with every plausible selection function and reporting how many traces each needs, or that none succeeds at the largest number of traces tried. A difference trace that stays flat is only evidence for the selection functions and the number of traces tested, so evaluators add a model-free test such as [leakage assessment](/leakage-assessment-tvla), which looks for any dependence of the power on the data. Kocher, Jaffe and Jun grouped the defences into three families: reducing the signal, adding noise and randomising timing and order, and designing protocols that tolerate leakage. Masking, proposed in the same year by Chari, Jutla, Rao and Rohatgi (CRYPTO 1999) and by Goubin and Patarin (CHES 1999), is now the main defence.

The program below runs the attack of this chapter against three simulated countermeasures, each with 5000 traces, and against the shuffled device with more traces.

<details><summary>Full program</summary>

```python title="defences.py"
import numpy as np
from leakage import SBOX, HW, simulate, dom, rank

KEY, SIGMA = 0x2B, 4.0
rng = np.random.default_rng(2001)             # fixed seed
TRUE = {}                                     # |D| over time of the true key, for the figure

def report(name, pts, T):
    D = np.abs(dom(pts, T))
    TRUE[name] = D[KEY]
    print(f"{name:34s} rank {rank(D, KEY):3d}   true peak {D[KEY].max():.3f}"
          f"   best wrong {np.delete(D, KEY, axis=0).max():.3f}")

report("unprotected, 5000 traces", *simulate(5000, KEY, SIGMA, rng))

pts, T = simulate(5000, KEY, SIGMA, rng)      # first-order Boolean masking
m = rng.integers(0, 256, 5000)                # a fresh mask for every encryption
T[:, 3] = HW[m] + rng.normal(0, SIGMA, 5000)  # the mask is handled at sample 3
T[:, 8] = HW[SBOX[pts ^ KEY] ^ m] + rng.normal(0, SIGMA, 5000)   # the masked value at 8
report("masked, 5000 traces", pts, T)

def shuffled(n):                              # the S-box for this byte runs in one of 16 slots
    pts, T = simulate(n, KEY, SIGMA, rng)
    slot = rng.integers(4, 20, n)
    leak = T[:, 8].copy()
    T[:, 8] = T[np.arange(n), slot]
    T[np.arange(n), slot] = leak
    return pts, T

report("shuffled, 5000 traces", *shuffled(5000))
pts, T = shuffled(5000)
report("shuffled, slots summed, 5000", pts, T[:, 4:].sum(axis=1, keepdims=True))
pts, T = shuffled(80000)
report("shuffled, slots summed, 80000", pts, T[:, 4:].sum(axis=1, keepdims=True))

v, mm = np.meshgrid(np.arange(256), np.arange(256), indexing="ij")
second = ((HW[mm] - 4) * (HW[v ^ mm] - 4)).mean(axis=1)    # average over all masks
print("second order: mean of (HW(m)-4)(HW(v^m)-4) = 2 - HW(v)/2 for every v:",
      bool(np.all(second == 2 - HW / 2)))
```

</details>

```text id="defences-out" output-of="defences"
unprotected, 5000 traces           rank   1   true peak 1.120   best wrong 0.721
masked, 5000 traces                rank  68   true peak 0.300   best wrong 0.472
shuffled, 5000 traces              rank  18   true peak 0.355   best wrong 0.447
shuffled, slots summed, 5000       rank  51   true peak 0.640   best wrong 1.365
shuffled, slots summed, 80000      rank   1   true peak 0.784   best wrong 0.596
second order: mean of (HW(m)-4)(HW(v^m)-4) = 2 - HW(v)/2 for every v: True
```

**Masking.** The device computes on $v \oplus m$ for a fresh random byte $m$ in every encryption and never handles $v$ itself; the mask is removed only at the end. For every value of $v$, the weight $\mathrm{HW}(v \oplus m)$ averaged over all masks is exactly 4, so the masked sample carries no information about any bit of $v$, and the limit of the correct guess's difference is 0. In the simulation the true key falls to rank 68. An attacker can still combine two samples, the one that handles the mask and the one that handles the masked value. The output's last line checks that the product of the two centred weights averages $2 - \mathrm{HW}(v)/2$ over all masks, so it depends on $v$ again. Kocher, Jaffe and Jun already listed such high-order selection functions, which combine several samples of a trace. Messerges published a second-order attack on masked software in 2000 (CHES), and the [leakage assessment chapter](/leakage-assessment-tvla#higher-order) tests for this kind of leak. The second-order attack works but needs far more traces, because the product multiplies the noise of two samples. The cost is fresh random bits in every encryption and a masked S-box table for each new mask; in hardware, glitches can combine the shares unless the design prevents it. [Masking in software](/masking-in-software) and [masking in hardware](/masking-in-hardware) develop the schemes.

**Shuffling.** If the 16 S-box operations of a round run in a random order, the target byte is handled at one of 16 samples, chosen afresh for each encryption. At any fixed sample the spike falls to $1/16$ of its height, and the true key drops to rank 18 at 5000 traces. An attacker who adds up the 16 candidate samples keeps the full spike, but the sum carries 16 times the noise variance, so the attack needs about 16 times as many traces: with 5000 traces it still fails (rank 51), and with 80,000 it succeeds again (rank 1). The cost is a random permutation per encryption and some control logic, and the protection is a constant factor. Kocher, Jaffe and Jun warned that randomised timing can often be compensated for, and that it should be possible to switch it off during evaluation so the underlying leak can be tested. [Hiding countermeasures](/hiding-countermeasures#shuffling) treats shuffling, random delays and noise generation.

**Smaller signal and more noise.** Balanced logic, which draws the same power for every value, makes $a$ smaller, and a noise generator makes $\sigma$ larger. Both raise the trace count as $\sigma_t^2/a^2$ but cannot make it infinite, since an attacker with unlimited traces can still average the reduced signal out of the noise. The costs are area and power.

**Limiting the traces per key.** A protocol that updates the key after a limited number of uses, or a counter that stops the device after too many encryptions, caps $N$ below what the attack needs. Key updates need a protocol that can change keys, and a use counter needs a key that is used only a bounded number of times over the device's life; neither fits a fixed storage or firmware key that is used at every boot.

![Absolute difference of means of the true key 0x2b over samples 0 to 19, each from 5000 simulated traces. Unprotected: a spike of 1.12 at sample 8. Masked with a fresh random byte: no spike, largest value 0.30. Shuffled over 16 slots: the spike is spread out and lost in noise, largest value 0.36.](figures/defences.svg)

*Figure 5. The true key's difference trace with each defence. Masking removes the spike; shuffling spreads it over 16 samples.*

<Quiz id="q6" />

<Quiz id="q7" />

## A last exercise {#exercise}

An attacker targets the device of this chapter ($a = 1$, $\sigma = 4$) and may select any of the 8 bits of $v$. Using the worst ghost of each bit from the ghost program and the rough rule with a margin of three standard deviations, which bit should the attacker choose, about how many traces does the rule predict for it, and how many times more would bit 2 need?

> [!SOLUTION] Show solution
>
> 1. The worst ghosts are the same for every key, because they depend only on $g \oplus k$, so the attacker can choose the bit before the attack. The smallest worst ghost is 0.4062, for bit 6, which leaves a gap of
>
>    $$
>    \varepsilon_6 = 1 - 0.4062 = 0.5938 .
>    $$
>
> 2. The rough rule gives
>
>    $$
>    N_6 = \left(\frac{6\sqrt{18}}{0.5938}\right)^2 \approx 1838 .
>    $$
>
> 3. Bit 2 has the largest worst ghost, 0.6094, and a gap of $\varepsilon_2 = 0.3906$. The trace count grows as $1/\varepsilon^2$, so
>
>    $$
>    \frac{N_2}{N_6} = \left(\frac{0.5938}{0.3906}\right)^2 \approx 2.31 .
>    $$
>
>    The choice of bit alone changes the cost of the attack by more than a factor of 2, which is one reason later attacks use all eight bits at once.

## Sources {#sources}

- Kocher, Jaffe and Jun, "Differential Power Analysis", CRYPTO 1999.
- Coron, Kocher and Naccache, "Statistics and Secret Leakage", Financial Cryptography 2000.
- Messerges, "Using Second-Order Power Analysis to Attack DPA Resistant Software", CHES 2000.
- Mangard, Oswald and Popp, *Power Analysis Attacks: Revealing the Secrets of Smart Cards*, Springer, 2007.
- NIST, FIPS 197, *Advanced Encryption Standard (AES)*, the S-box table and the example key.
