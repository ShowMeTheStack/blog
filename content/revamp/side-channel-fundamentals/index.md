---
title: "Side Channels: Taxonomy, Covert Channels, Leakage Models and Channel Capacity"
slug: "side-channel-fundamentals"
date: "2026-12-24"
updated: "2026-12-24"
description: "What a side channel is, how the known channels are classified, how a covert channel differs from a side channel, and the three numbers that describe any leak: a leakage function, a signal-to-noise ratio and a channel capacity, each computed on simulated data."
tags: [hardware-security, side-channels, covert-channels, leakage-models, hamming-weight, snr, channel-capacity, information-theory]
series: "hardware-security"
series_order: 71
teaches: [hws-side-channel-definition, hws-side-channel-taxonomy, hws-covert-vs-side, hws-leakage-function, hws-snr, hws-bsc-capacity]
mentions: [hws-timing-side-channel-root, entropy]
prerequisites: [control-flow-attestation, timing-as-a-signal-and-cycle-counters]
merged_from: []
---

The previous part protected a program from being made to do something its author never wrote. This part asks what an attacker can learn from a program that runs exactly as written. A correct implementation of a strong cipher can still give its key away through how long it takes, how much current it draws, or which cache lines it leaves behind. As Kocher, Jaffe and Jun wrote in 1999, a correct implementation of a strong protocol is not necessarily secure.

This chapter defines and classifies side channels, separates them from covert channels, describes any leak by a leakage function, a signal-to-noise ratio and a channel capacity, and ties each countermeasure family to the part of the model it attacks. All data is simulated from a stated model.

**Prerequisites:** [Time as a signal](/timing-as-a-signal-and-cycle-counters) for cycle counters and measurement noise. A little probability (variance and the Gaussian distribution) is enough for the rest.

## What a side channel is {#definition}

Cryptography analyses an algorithm as a black box: the attacker sees inputs and outputs, and security rests on how hard it is to compute the key from them. A real device runs one particular implementation. While it computes, it takes time, draws current, radiates an electromagnetic field and changes the state of caches and predictors that other programs share. Each of these effects can depend on the data, and so on the key. An attacker who observes one of them sees the inputs and outputs plus a noisy view of the inside.

> [!DEFINITION] Side channel
> A side channel is an observable effect of a computation, other than its specified outputs, that depends on secret data. A side-channel attack measures that effect and uses a model of how the effect depends on the secret to recover the secret.

Every channel has three parts. The **source** is the secret-dependent behaviour of the victim, such as a branch on a key bit or a table lookup indexed by a key byte. The **medium** is the shared resource or physical quantity that the behaviour disturbs: a cache set, the supply current, the total running time. The **receiver** is the measurement: a timer read by attacker code, an oscilloscope across a resistor, a probe near the chip. Taking away any one of the three closes the channel. [Time as a signal](/timing-as-a-signal-and-cycle-counters#root) explains why execution time depends on data, through branches, operand-dependent instructions and caches; here time is one medium among several.

Side-channel attacks are passive: the attacker observes the computation and does not change it. Fault attacks are active. They disturb the computation with a voltage glitch, a laser pulse or repeated DRAM row activations and learn from the faulty result, and they have their own part, starting with [why faults happen](/why-faults-happen-timing-violations).

Between the source and the analysis, an instrument samples the quantity and noise joins along the way. Kocher, Jaffe and Jun list the main noise sources for power measurements: electromagnetic and thermal noise, quantisation errors when the device clock and the sampling clock do not match, and traces that are not aligned in time. A series of samples recorded during one run of an operation is a **trace** $t$; an attack uses $N$ traces. A **simple** attack reads the secret from one trace or a few, which works when the secret changes what the device does, such as which instructions run. A **differential** or statistical attack combines many traces so that the noise averages away, which works even when the secret only changes values the device handles.

## A taxonomy of side channels {#taxonomy}

The known side channels fall into three families, which differ in where the medium lives and what the receiver needs. Figure 1 draws the tree.

![A tree. The root, side channels, has three branches. Microarchitectural channels read shared CPU state: caches (Prime+Probe, Flush+Reload), transient execution (Spectre, Meltdown) and other state (predictors, TLBs, ports, the bus, DRAM). Physical channels need a probe or sensor: power (SPA, DPA, CPA), electromagnetic emanation, and acoustic, thermal or optical emission. Software-visible timing covers early exits in compares and PIN checks, exponentiation whose time depends on key bits, and remote timing over a network.](figures/taxonomy.svg)

*Figure 1. Side channels grouped by where the secret-dependent state lives and what the receiver measures.*

**Microarchitectural channels.** The medium is state inside the processor that two security domains share: cache lines, branch predictor entries, TLB entries, execution ports, buses and DRAM row buffers. The receiver is ordinary software with a clock on the same machine, so no physical access is needed. [Cache attacks](/cache-attack-classes) such as Prime+Probe and Flush+Reload learn which cache lines the victim used. [Transient-execution attacks](/transient-execution-attacks-model) such as Spectre and Meltdown make the processor touch secret data on a path that is later rolled back, then read the cache state it left behind. The other shared structures are covered in [timing channels beyond the cache](/beyond-the-cache-core-timing-channels), [bus contention channels](/bus-contention-and-dma-timing-channels) and [system-level channels](/system-level-timing-channels).

**Physical channels.** The medium is a physical quantity and the receiver is an instrument near the device or attached to it. CMOS logic draws current when its outputs switch, so the [supply current depends on the data](/why-power-leaks#cmos); [simple](/simple-power-analysis), [differential](/differential-power-analysis) and [correlation power analysis](/correlation-power-analysis) read it. The same currents create a field that a near-field probe picks up in [electromagnetic analysis](/electromagnetic-analysis). Sound, heat and photon emission have also carried secrets. These channels usually need the attacker close to the device, so they matter most for smart cards and embedded devices. The boundary is not sharp: an energy counter that software can read turns power into a [software-visible channel](/software-visible-power-channels).

**Software-visible timing.** The medium is the total running time of one operation, as seen by its caller, on the same machine or across a network. An early-exit compare that stops at the first wrong byte, or a modular exponentiation that does extra work for each 1 bit of the exponent, leaks through its duration alone, without any shared hardware state. [Timing attacks on software](/timing-attacks-on-software) works through both.

The families overlap: a cache attack ends in a timing measurement, and a Spectre attack usually reads its result through a cache channel. The axes below cut across the tree.

| Axis | Values | Example |
|---|---|---|
| Who drives the source | a cooperating sender (covert) or an unaware victim (side) | the next section |
| Traces needed | simple (one or a few) or statistical (many) | SPA and DPA |
| Prior access to a copy of the device | non-profiled or profiled | CPA and [template attacks](/template-and-profiled-attacks) |
| Attacker position | physical access, code on the same machine, remote | power probe, cache spy, network timing |
| What a cache attack observes | total time, per-access trace, or which lines were touched | [time-, trace- and access-driven](/cache-attack-classes) |
| Effect on the device | passive observation or active fault | DPA and fault analysis |

<Quiz id="q1" />

## Covert channels and side channels {#covert}

The idea that a program can leak through channels nobody designed for communication is older than side-channel cryptanalysis. In 1973, Lampson described the confinement problem (Communications of the ACM). A customer calls a service program written by someone else and hands it private data. Access control can stop the service from reading anything else, but the customer also needs to know that the service cannot pass the data to its owner.

Lampson listed the ways a service could leak: keep the data in its memory until the owner calls, write a permanent file in the owner's directory, create a temporary file (a legitimate action that cannot reasonably be forbidden) and give the owner access to it while it exists, send a message, or encode the data in the bill. If the system stops a file from being open for reading and writing at once, the service can use three files as shared Boolean variables, one for the data bit and two as clocks for a handshake, and stream bits to a concurrent program. It can also vary its ratio of computing to input and output, or its paging rate, while a concurrent process watches the system's performance.

He sorted these into **storage channels** (storage that the supervisor maintains and the service can write), **legitimate channels** used for the wrong purpose (the bill), and **covert channels**, which are not intended for information transfer at all, such as the service's effect on the system load. To confine a program, the caller must determine all its inputs to legitimate and covert channels, which Lampson called masking, and the supervisor must enforce that, by slowing the program or generating spurious disk references if needed. Because enforcement may be expensive, he proposed bounding the capacity of covert channels instead. He also noted that the load channel is noisy, but that coding gets information through reliably however small the effect, as long as it is nonzero. Both remarks lead to the capacity measure below.

The US Department of Defense's Trusted Computer System Evaluation Criteria of 1985 (the Orange Book) fixed the modern vocabulary. A **covert storage channel** is one where one process writes a storage location, directly or indirectly, and another reads it. A **covert timing channel** is one where one process signals by modulating its own use of a resource, such as processor time, so that a second process sees its response time change. On a modern processor the sender is called the **trojan** and the receiver the **spy**. A trojan that sends a 1 by filling a cache set and a 0 by leaving it alone, while the spy times its own accesses to that set, runs a covert channel through the cache. Strictly, under these definitions it is a storage channel, since the trojan writes cache state that the spy reads, but because the spy reads it by timing, such microarchitectural channels are conventionally called timing channels.

A side channel uses the same media with one difference: the sender does not want to communicate. The victim runs its normal code, and its secret-dependent behaviour is the message, in whatever encoding the code produces. Figure 2 shows the two cases side by side.

![Two panels with the same layout: a sender on the left, a shared resource in the middle and a receiver on the right, separated from the sender by a dashed isolation boundary. Top, a covert channel: a trojan sends bits on purpose through a shared cache, bus or system load to a spy, so the trojan picks the best encoding. Bottom, a side channel: a victim runs normal code on a secret, the shared resource or a physical effect carries traces of it, and an attacker measures and infers, so the victim's data picks the encoding.](figures/covert-vs-side.svg)

*Figure 2. The same medium used two ways. In a covert channel both ends cooperate; in a side channel only the receiver does.*

The difference makes the covert channel an upper bound. A trojan chooses when to send, how long each symbol lasts and how to encode it. A victim's leak is one unchosen use of the same medium, so it cannot carry more information per second than a cooperating trojan could; the capacity section makes this exact. Researchers therefore often build a covert channel first, to show that a medium carries information and how fast. If even a trojan cannot get bits across, no side channel through that medium can leak. The converse does not hold: an attack must still find victim code whose secret moves the medium.

Covert channels matter in their own right whenever a malicious program is confined, such as a browser plugin or a tenant in a cloud virtual machine. The Orange Book gave a rule of thumb for how fast is too fast: a covert channel faster than 100 bits per second is high, because that was about the rate of a computer terminal, and channels slower than 1 bit per second are acceptable in most environments. It also asked systems to audit the use of channels faster than 1 bit in 10 seconds.

<Quiz id="q2" />

## Leakage functions {#leakage}

To attack a channel, or to judge how badly it leaks, one needs a model of how the observed number depends on the secret. Analysis targets an **intermediate value** that depends on a known input and a small part of the key, so that the attacker can guess that part. For AES the standard choice is the [S-box output in the first round](/aes-inside-out#first-round),

$$
v = S(p \oplus k),
$$

where $p$ is a known plaintext byte and $k$ one key byte, so there are only 256 guesses for $k$.

> [!DEFINITION] Leakage function
> A leakage function $L$ maps the intermediate value $v$, and where needed the value $v$ replaces, to the part of the observation that depends on it. One sample is modelled as
> $$
> t = a\,L(v) + w ,
> $$
> where $a$ is a gain and $w$, independent of $v$, collects everything else: other activity in the device and measurement noise.

The common leakage functions are these.

- **Identity**, $L(v) = v$: the observation reveals the whole value. It is the most an observation can carry, and profiled attacks use it to learn a separate response for each value.
- **Hamming weight**, $L(v) = \mathrm{HW}(v)$, the number of 1 bits. It fits buses and registers that are reset to 0 before each value is driven onto them, and Kocher, Jaffe and Jun observed that the power of modular multipliers, though it depends on the design, is often strongly correlated with operand values and their Hamming weights.
- **Hamming distance**, $L(v) = \mathrm{HD}(v, v') = \mathrm{HW}(v \oplus v')$, the number of bits that change when $v$ overwrites $v'$ in a register or on a bus. CMOS logic spends its dynamic power on transitions, which is why this model often fits hardware best; [why power leaks](/why-power-leaks#which-model) derives both models from the circuit.
- **One bit**, $L(v)$ = bit $b$ of $v$: the selection function of the original differential power analysis.
- **Cache line**, $L = \lfloor x/16 \rfloor$ for a lookup $T[x]$ in a line-aligned table of 4-byte entries with 64-byte lines: 16 entries share a line, so a cache channel shows the top 4 bits of the index $x$ and nothing about the bottom 4. The index is the table input; in a first-round AES lookup it is $x = p \oplus k$.

Here is a worked example. With $p$ = 0x24 and $k$ = 0x2b, the XOR is $p \oplus k$ = 0x0f, and the AES S-box gives $v = S(\text{0x0f})$ = 0x76, which is `0111 0110` in binary. The identity model gives 118 and the Hamming weight model gives 5. If $v$ overwrites the register that held $p$, then $v \oplus p$ = 0x52, which is `0101 0010`, and the Hamming distance model gives 3. Bit 0 of $v$ is 0. A cache channel sees the lookup index $p \oplus k$ = 0x0f, so the cache-line model gives line $\lfloor 15/16 \rfloor = 0$, which tells an attacker who knows $p$ the top 4 bits of $k$. Figure 3 follows the same numbers through the model.

![Five stages from top to bottom, each with an example on the right. A known input p = 0x24 and a secret key byte k = 0x2b give the intermediate value v = S(p xor k); p xor k = 0x0f and v = S(0x0f) = 0x76, and a leakage function maps v to a number: identity gives 118, Hamming weight gives 5, and Hamming distance from p gives 3. The device scales it by a gain a and adds other activity and noise w, so t = a L(v) + w. The analysis reads one trace (simple attacks) or uses statistics over many traces.](figures/leakage-pipeline.svg)

*Figure 3. The leakage model as a pipeline. Only the leakage function and the gain carry the secret; everything else the device adds is noise.*

The chapter's simulations share a small Python module. It builds the AES S-box from its definition, checks it against two entries of the FIPS 197 table, and defines three leakage functions.

```python id="leakage-models"
# Three leakage functions of the value v that replaces prev in a register.
MODELS = {
    "identity": lambda v, prev: v,              # the value itself
    "HW": lambda v, prev: HW[v],                # number of 1 bits in v
    "HD": lambda v, prev: HW[v ^ prev],         # number of bits that change
}
```

A leakage function is a model and is never exactly right: a real device leaks a weighted mix of bits and transitions, plus effects such as glitches. An attack only needs a model that correlates with the true leakage; fitting the true leakage closely is the job of [profiled attacks](/template-and-profiled-attacks).

<Quiz id="q3" />

## Signal, noise and the signal-to-noise ratio {#snr}

Two leaks with the same leakage function can differ enormously in how exploitable they are. Mangard, Oswald and Popp split one sample of a trace into a part that depends on the targeted value, the **signal**, and a part that varies for other reasons, the **noise**. The noise has two sources: electronic noise, and switching noise from other activity that the attacker cannot predict.

> [!DEFINITION] Signal-to-noise ratio
> For one sample $t = a\,L(v) + w$, with $v$ varying over the inputs,
> $$
> \mathrm{SNR} = \frac{\mathrm{Var}(a\,L(v))}{\mathrm{Var}(w)} = \frac{a^2\,\mathrm{Var}(L(v))}{\sigma_w^2} .
> $$

This is a ratio of variances, that is, of powers. Some papers report the ratio of standard deviations instead, which is the square root of this one, so an amplitude SNR of 3 is a power SNR of 9. In decibels the two agree, since $10\log_{10}$ of a power ratio equals $20\log_{10}$ of the amplitude ratio. This chapter uses the variance ratio.

Take the Hamming weight of a uniformly random byte. Its 8 bits are independent and each is 1 with probability one half, so each bit has variance $\tfrac14$ and

$$
\mathrm{Var}(\mathrm{HW}(v)) = 8 \times \tfrac14 = 2 .
$$

With gain $a = 1$ and Gaussian noise of standard deviation $\sigma = 1$, the SNR is $2/1 = 2$, or 3.0 dB. With $\sigma = 2$ it is $2/4 = 0.5$, or $-3.0$ dB. As an amplitude ratio the second case would be $\sqrt{0.5} = 0.707$, so check a paper's definition before comparing its numbers.

Other activity counts as noise even with a perfect instrument. Suppose the targeted byte travels on a 32-bit bus together with 24 other bits that look random to the attacker. Under the Hamming weight model those bits add variance $24 \times \tfrac14 = 6$, and with $\sigma = 1$

$$
\mathrm{SNR} = \frac{2}{6 + 1} = 0.286 ,
$$

or $-5.4$ dB. This switching noise is why parallel hardware leaks less per byte than an 8-bit microcontroller.

Averaging works on electronic noise only. If the device processes the same input $n$ times and the attacker averages the $n$ samples, the electronic noise variance falls to $\sigma^2/n$, while the other data the device handles repeats with the input and does not average out. With $\sigma = 4$ the SNR is $2/16 = 0.125$, and the average of 16 repetitions brings it to

$$
\frac{2}{16/16} = 2 .
$$

The SNR can also be estimated from traces: group the samples by their leakage value (on real traces, by the targeted value), take the variance of the group means as the signal and the average variance inside a group as the noise.

```python id="leakage-snr"
def snr(h, t):
    """Signal-to-noise ratio of samples t grouped by their leakage value h:
    the variance of the group means over the average variance inside a group."""
    groups = np.unique(h)
    w = np.array([np.mean(h == g) for g in groups])          # share of samples in each group
    means = np.array([t[h == g].mean() for g in groups])
    inside = np.array([t[h == g].var() for g in groups])
    signal = np.sum(w * (means - np.sum(w * means)) ** 2)
    return signal / np.sum(w * inside)
```

<details><summary>Full program</summary>

```python title="leakage.py" id="leakage-full"
"""Leakage functions and the signal-to-noise ratio of simulated leakage (numpy)."""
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
assert SBOX[0x00] == 0x63 and SBOX[0x53] == 0xED     # two entries of the FIPS 197 table
HW = np.array([bin(x).count("1") for x in range(256)])

# Three leakage functions of the value v that replaces prev in a register.
MODELS = {
    "identity": lambda v, prev: v,              # the value itself
    "HW": lambda v, prev: HW[v],                # number of 1 bits in v
    "HD": lambda v, prev: HW[v ^ prev],         # number of bits that change
}


def snr(h, t):
    """Signal-to-noise ratio of samples t grouped by their leakage value h:
    the variance of the group means over the average variance inside a group."""
    groups = np.unique(h)
    w = np.array([np.mean(h == g) for g in groups])          # share of samples in each group
    means = np.array([t[h == g].mean() for g in groups])
    inside = np.array([t[h == g].var() for g in groups])
    signal = np.sum(w * (means - np.sum(w * means)) ** 2)
    return signal / np.sum(w * inside)
```

</details>

For each case of this section, the program below simulates 100,000 encryptions with key byte 0x2b and compares the SNR estimated from them with the exact SNR over all 256 inputs.

```python title="snr.py"
import numpy as np
from leakage import SBOX, MODELS, snr

rng = np.random.default_rng(2026)          # fixed seed: the same output on every run
N, KEY = 100_000, 0x2B                     # simulated encryptions, secret key byte
ALL = np.arange(256)
CASES = [("HW", 0.5, 0, 1), ("HW", 1, 0, 1), ("HW", 2, 0, 1), ("HW", 1, 24, 1),
         ("HD", 1, 0, 1), ("HW", 4, 0, 1), ("HW", 4, 0, 16)]

print("model  sigma  other bits  runs  exact SNR  simulated SNR    dB")
for name, sigma, other, runs in CASES:
    L = MODELS[name]
    var_signal = L(SBOX[ALL ^ KEY], ALL).var()           # over all 256 inputs p
    var_noise = other / 4 + sigma ** 2 / runs            # other bits + averaged noise
    p = rng.integers(0, 256, N)                          # known random inputs
    h = L(SBOX[p ^ KEY], p)                              # v = S(p ^ k) overwrites p
    t = (h + rng.binomial(other, 0.5, N)
         + rng.normal(0, sigma, (runs, N)).mean(axis=0))
    exact, sim = var_signal / var_noise, snr(h, t)
    print(f"{name:<6} {sigma:>5} {other:>11} {runs:>5} {exact:>10.3f} "
          f"{sim:>14.3f} {10 * np.log10(exact):>5.1f}")
```

```text id="snr-out" output-of="snr"
model  sigma  other bits  runs  exact SNR  simulated SNR    dB
HW       0.5           0     1      8.000          8.001   9.0
HW         1           0     1      2.000          2.004   3.0
HW         2           0     1      0.500          0.494  -3.0
HW         1          24     1      0.286          0.287  -5.4
HD         1           0     1      1.814          1.800   2.6
HW         4           0     1      0.125          0.122  -9.0
HW         4           0    16      2.000          2.009   3.0
```

Every estimate is within 0.014 of the exact value. The Hamming distance case has signal variance 1.814 rather than 2, because $v \oplus p = S(p \oplus k) \oplus p$ does not take every byte value equally often. Figure 4 shows what the SNR measures: at SNR 8 the samples form tight columns around the group means, and at SNR 0.5 the columns overlap so much that one sample says little about $v$.

![Two scatter plots of 600 simulated samples t = HW(v) + noise against HW(v). Left, noise standard deviation 0.5: the points form tight columns around a rising line of group means, SNR 8. Right, standard deviation 2: the same line of group means, but the columns overlap heavily, SNR 0.5.](figures/snr-scatter.svg)

*Figure 4. The signal is the spread of the group means; the noise is the spread inside each column.*

The SNR sets the cost of every statistical attack. For correlation power analysis the correct key's correlation is $1/\sqrt{1 + 1/\mathrm{SNR}}$, derived in [how strong the correct correlation can be](/correlation-power-analysis#theory), and at small SNR the number of traces an attack needs grows in proportion to $1/\mathrm{SNR}$.

<Quiz id="q4" />

<Quiz id="q5" />

## The capacity of a noisy channel {#capacity}

For a covert channel, and for any leak read out bit by bit, the question is how many bits per second get through despite errors. The simplest model is the **binary symmetric channel**: the receiver gets the sent bit with probability $1 - p$ and the flipped bit with probability $p$, independently for each bit.

The answer uses the binary entropy function, the [entropy](/probability-and-statistics-for-ml#entropy) of a bit that is 1 with probability $p$:

$$
H(p) = -p\log_2 p - (1-p)\log_2(1-p) ,
$$

with $H(0) = H(1) = 0$ and a maximum of 1 bit at $p = 0.5$.

> [!THEOREM] Capacity of the binary symmetric channel
> A binary symmetric channel with error rate $p$ has capacity
> $$
> C = 1 - H(p)
> $$
> bits per symbol. Any rate below $C$ can be achieved with an error probability as small as desired by coding over long blocks, and no rate above $C$ can.

> [!PROOF]
> The information that the received bit $Y$ carries about the sent bit $X$ is $I(X;Y) = H(Y) - H(Y \mid X)$. Given $X$, the output is $X$ flipped with probability $p$, so $H(Y \mid X) = H(p)$ whatever the input distribution. $Y$ is a single bit, so $H(Y) \le 1$, with equality when $Y$ is equally likely to be 0 or 1, which happens when $X$ is. The largest value of $I(X;Y)$ over all input distributions is therefore $1 - H(p)$. That the maximum can be approached with vanishing error, and not exceeded, is Shannon's noisy-channel coding theorem of 1948.

For $p = 0.1$,

$$
\begin{aligned}
H(0.1) &= 0.1\log_2 10 + 0.9\log_2\tfrac{1}{0.9}\\
&= 0.332 + 0.137 = 0.469,
\end{aligned}
$$

so $C = 1 - 0.469 = 0.531$ bits per symbol: one wrong bit in ten costs almost half the channel. Figure 5 shows the whole curve, which is symmetric: at $p = 0.9$ the receiver simply inverts every bit, and the capacity is again 0.531. At $p = 0.5$ the output is independent of the input and the capacity is 0.

![The curve C = 1 - H(p) for error rates p from 0 to 1. It is 1 bit per symbol at p = 0 and at p = 1, falls to 0 at p = 0.5, and is symmetric about 0.5. A marked point at p = 0.1 shows C = 0.531.](figures/capacity.svg)

*Figure 5. Capacity of a binary symmetric channel. Only an error rate of exactly one half closes the channel.*

A channel that sends $R$ symbols per second carries at most $R \times C$ bits per second. The program below prints $H(p)$ and $C$ for several error rates, then simulates a timing covert channel: a 0 costs the spy's measurement 100 cycles and a 1 costs 120, the noise is Gaussian with $\sigma = 8$ cycles, and the spy decides 1 above 110. An error needs noise beyond the threshold, 10 cycles or $10/8 = 1.25$ standard deviations away.

```python title="capacity.py"
from math import erfc, log2, sqrt
import numpy as np

def H(p):
    """Binary entropy in bits, with H(0) = H(1) = 0."""
    return 0.0 if p in (0, 1) else -p * log2(p) - (1 - p) * log2(1 - p)

print("error rate p    H(p)   capacity 1 - H(p)")
for p in (0, 0.01, 0.05, 0.1, 0.2, 0.3, 0.5, 0.9):
    print(f"{p:>12}  {H(p):.4f}  {1 - H(p):.4f}")

# A simulated timing covert channel: a 0 costs the spy 100 cycles, a 1 costs 120.
rng = np.random.default_rng(2026)                     # fixed seed
bits = rng.integers(0, 2, 100_000)                    # the trojan's message
cycles = 100 + 20 * bits + rng.normal(0, 8, bits.size)   # Gaussian noise, sigma 8
p_sim = float(np.mean((cycles > 110) != bits))        # the spy says 1 above 110
p_theory = 0.5 * erfc((10 / 8) / sqrt(2))             # P(noise > 10 cycles)
print(f"timing channel: error rate {p_sim:.4f} (theory {p_theory:.4f}), "
      f"capacity {1 - H(p_sim):.4f}")
print(f"at 1000 symbols per second: {1000 * (1 - H(p_sim)):.0f} bits per second")
q, p = 0.25, 0.1                     # a victim whose secret bit is 1 a quarter of the time
print(f"victim with P(1) = {q}: I(X;Y) = {H(q * (1 - p) + (1 - q) * p) - H(p):.4f}")
```

```text id="capacity-out" output-of="capacity"
error rate p    H(p)   capacity 1 - H(p)
           0  0.0000  1.0000
        0.01  0.0808  0.9192
        0.05  0.2864  0.7136
         0.1  0.4690  0.5310
         0.2  0.7219  0.2781
         0.3  0.8813  0.1187
         0.5  1.0000  0.0000
         0.9  0.4690  0.5310
timing channel: error rate 0.1055 (theory 0.1056), capacity 0.5139
at 1000 symbols per second: 514 bits per second
victim with P(1) = 0.25: I(X;Y) = 0.4123
```

The simulated error rate matches the Gaussian tail probability, and at 1000 symbols per second the channel carries about 514 bits per second, five times the Orange Book's threshold for a high-bandwidth channel. Two levels a distance $d$ apart with Gaussian noise of standard deviation $\sigma$ and a threshold halfway between them give $p = Q(d/2\sigma)$, where $Q$ is the Gaussian tail probability. Halving the noise to $\sigma = 4$ moves the threshold 2.5 standard deviations away, the error rate falls to 0.0062 and the capacity rises to 0.946.

The last line makes the covert-channel upper bound exact. A side channel is the same channel with an input distribution fixed by the victim's data. If the victim's secret bit is 1 only a quarter of the time, the received bit is 1 with probability $0.25 \times 0.9 + 0.75 \times 0.1 = 0.3$, and the information per symbol is $H(0.3) - H(0.1) = 0.881 - 0.469 = 0.412$ bits, less than the 0.531 that a trojan sending uniform bits gets. Capacity is the maximum over all input distributions, so no victim can beat it.

The model has limits. Capacity needs long error-correcting codes, and real channels also lose synchronisation (bits inserted or deleted) and suffer bursts of errors when an interrupt hits. [Cache covert channels](/cache-covert-channels) builds the protocols that deal with these.

**Problem.** A spy can sample a covert channel in three ways: 1000 symbols per second with error rate 0.2, 500 symbols per second with error rate 0.01, or 2000 symbols per second with error rate 0.3. Which gives the highest information rate?

> [!SOLUTION] Show solution
>
> 1. Read the capacities from the table: $C(0.2) = 0.2781$, $C(0.01) = 0.9192$ and $C(0.3) = 0.1187$ bits per symbol.
> 2. Multiply by the symbol rates:
>
>    $$
>    \begin{aligned}
>    1000 \times 0.2781 &= 278 \text{ bits/s},\\
>    500 \times 0.9192 &= 460 \text{ bits/s},\\
>    2000 \times 0.1187 &= 237 \text{ bits/s}.
>    \end{aligned}
>    $$
>
> 3. The slow, clean option wins with 460 bits per second. A faster symbol rate pays off only if the error rate does not rise too much, so the trade-off has to be computed.

<Quiz id="q6" />

<Quiz id="q7" />

<Quiz id="q8" />

## Information and attack success {#metrics}

An evaluator wants to know how much an implementation leaks about the key, and how well a given attack uses it. In 2009, Standaert, Malkin and Yung proposed a framework that separates the two questions (EUROCRYPT). Their adversary targets a key class, such as one key byte, observes the leakage of encryptions with known inputs, and outputs key candidates ordered from most to least likely.

The framework uses two kinds of metric. An **information-theoretic metric**, the mutual information between the key class and the leakage, measures how much the implementation reveals, independently of any particular attack. **Security metrics** measure a particular adversary: the **success rate** of order $o$ is the probability that the correct key is among the adversary's first $o$ candidates, and the **guessing entropy** is the expected position of the correct key in its list. Both are developed in [success rate, key rank and trace counts](/success-rate-key-rank-and-trace-counts#success-rate). Mutual information computed from the true leakage distribution bounds what any attack can extract; a security metric shows how much of it one attack, with its own model, actually uses.

For one sample of Hamming weight leakage of a uniform byte, the mutual information can be computed exactly. Without noise, the identity model would reveal all 8 bits of $v$, while the Hamming weight reveals only the entropy of the weight itself. With noise the information falls with the SNR; the program below integrates the Gaussian densities numerically.

<details><summary>Full program</summary>

```python title="mi.py"
import numpy as np
from leakage import HW

# Mutual information between a uniform byte v and one sample t = HW(v) + noise.
P = np.bincount(HW, minlength=9) / 256            # P(HW = 0), ..., P(HW = 8)
print(f"no noise: identity leaks 8 bits, HW leaks {-(P * np.log2(P)).sum():.4f} bits")
print("sigma    SNR   I(v; t) bits   1/2 log2(1 + SNR)")
for sigma in (0.25, 0.5, 1, 2, 4):
    t = np.linspace(-8 * sigma - 1, 9 + 8 * sigma, 40_001)
    dt = t[1] - t[0]
    f = np.exp(-(t[None, :] - np.arange(9)[:, None]) ** 2 / (2 * sigma ** 2))
    f /= sigma * np.sqrt(2 * np.pi)                    # f[h] is the density of t given HW = h
    mix = P @ f                                        # the density of t
    with np.errstate(divide="ignore", invalid="ignore"):
        terms = np.where(f > 0, f * np.log2(f / mix), 0.0)
    info = (P @ terms).sum() * dt
    snr = 2 / sigma ** 2                               # Var(HW) = 2
    print(f"{sigma:>5} {snr:>6.3f} {info:>14.4f} {0.5 * np.log2(1 + snr):>19.4f}")
```

</details>

```text id="mi-out" output-of="mi"
no noise: identity leaks 8 bits, HW leaks 2.5442 bits
sigma    SNR   I(v; t) bits   1/2 log2(1 + SNR)
 0.25 32.000         2.3820              2.5222
  0.5  8.000         1.5832              1.5850
    1  2.000         0.7921              0.7925
    2  0.500         0.2925              0.2925
    4  0.125         0.0850              0.0850
```

A noise-free Hamming weight sample carries 2.544 bits about $v$. At SNR 2 one sample carries 0.792 bits, and at SNR 0.125 only 0.085 bits. The last column is $\tfrac12\log_2(1 + \mathrm{SNR})$, the capacity of a channel with Gaussian noise at that SNR, which bounds the information of any leakage with the same signal variance. The Hamming weight leakage comes very close to the bound until the SNR is so high that the 2.544 bits of the weight itself become the limit. As the SNR goes to 0 both approach $\mathrm{SNR}/(2\ln 2)$, which is the information-theoretic reason for the $1/\mathrm{SNR}$ growth in trace counts.

The framework has limits. The mutual information needs the true leakage distribution, which an evaluator can only estimate from many traces on a device it controls. A large value says an attack with a perfect model would succeed quickly; an attack with a poor model may do much worse, and one attack failing is weak evidence of security. Leakage detection tests such as [TVLA](/leakage-assessment-tvla) answer a third, simpler question: is there any dependence at all?

## Countermeasure families {#countermeasures}

Each countermeasure removes or weakens one part of the model: the source, the medium, the receiver's signal, or the noise around it. Later chapters develop each family.

| Family | What it changes in the model | Examples | Cost |
|---|---|---|---|
| [Constant time](/constant-time-programming) | makes the leakage function constant for time and cache media: no secret-dependent branches, memory addresses or variable-latency instructions | constant-time compare, table lookup by scanning, data-independent-timing modes | slower code; care with compilers |
| [Masking](/masking-in-software#shares) | splits $v$ into $d+1$ random shares so that any $d$ observations are independent of $v$ | Boolean and arithmetic masking, threshold implementations | randomness and extra work for every operation |
| [Hiding](/hiding-countermeasures#hiding-vs-masking) | lowers the signal (balanced logic) or spreads it in time (random delays, shuffling, dummy instructions), so the SNR falls | dual-rail logic, shuffled S-box order | area, power, speed |
| [Partitioning](/defending-caches) | removes the shared medium between domains | cache partitioning, flushing state on a domain switch, separate cores | less sharing, lower performance |
| Noise | raises $\sigma_w^2$, so the SNR falls | noise generators, timer coarsening, jitter | the channel stays open; only the trace count grows |
| Leakage-resilient protocols | limit what any one key can leak | key updates, key use counters | protocol changes |

Kocher, Jaffe and Jun made three remarks that still apply. Reducing the signal generally cannot make it zero, so enough traces still succeed. Adding noise only multiplies the traces needed: at small SNR, halving the SNR doubles them. Randomised timing and order can often be undone in processing, and several vulnerable products passed reviews that used naive analysis, so such obfuscation should be possible to switch off during certification testing.

Countermeasures are evaluated in four ways: leakage detection tests such as Welch's $t$-test, [for timing](/testing-for-timing-leaks-welch-and-dudect) and [for power traces](/leakage-assessment-tvla); attacks with the best available model and many traces; formal arguments, such as verified constant-time code and proofs about masking; and measured overhead. A countermeasure that changes only the measured quantity, such as noise, is judged by how many traces the best attack needs; one that removes the dependence, such as constant-time code or partitioning, is judged by whether any dependence remains.

> [!NOTE]
> Lampson's masking and cryptographic masking are different ideas with the same name. Lampson's rule makes the caller set every input to a covert channel. Cryptographic masking randomises the values a device processes so that each one alone is independent of the secret.

## A last exercise {#exercise}

The timing covert channel from the capacity section runs at 1000 symbols per second with levels 100 and 120 cycles and noise $\sigma = 8$, so with the exact error rate $Q(1.25) = 0.106$ it carries about 513 bits per second (the simulation above measured 514). A defender adds timer jitter that doubles the noise to $\sigma = 16$. The trojan considers halving its symbol rate and letting the spy average two measurements per symbol. What does the jitter do to the information rate, and does averaging help?

> [!SOLUTION] Show solution
>
> 1. With $\sigma = 16$ the threshold is $10/16 = 0.625$ standard deviations from each level, so $p = Q(0.625) = 0.266$ and $C = 1 - H(0.266) = 0.164$. At 1000 symbols per second the channel carries 164 bits per second.
> 2. Averaging two measurements divides the noise variance by 2, so the effective standard deviation is $16/\sqrt{2} = 11.31$. The threshold is then $10/11.31 = 0.884$ standard deviations away, $p = Q(0.884) = 0.188$ and $C = 0.302$.
> 3. At 500 symbols per second that is
>
>    $$
>    500 \times 0.302 = 151 \text{ bits/s},
>    $$
>
>    less than the 164 bits per second without averaging, so averaging does not help here.
> 4. The jitter cut the rate from about 513 to 164 bits per second, but the channel is still above the Orange Book's 100 bits per second. Noise lowers the capacity but cannot bring it to zero while the two levels differ; closing the channel needs constant time, partitioning or Lampson's enforcement.

The next chapter, [timing attacks on software](/timing-attacks-on-software), applies these ideas to the oldest side channel: the running time of a compare and of a modular exponentiation.

## Sources {#sources}

- Lampson, "A Note on the Confinement Problem", Communications of the ACM, 1973.
- Department of Defense, *Trusted Computer System Evaluation Criteria* (DoD 5200.28-STD, the Orange Book), 1985.
- Kocher, Jaffe and Jun, "Differential Power Analysis", CRYPTO 1999.
- Ge, Yarom, Cock and Heiser, "A Survey of Microarchitectural Timing Attacks and Countermeasures on Contemporary Hardware", Journal of Cryptographic Engineering, 2018.
- Mangard, Oswald and Popp, *Power Analysis Attacks: Revealing the Secrets of Smart Cards*, Springer, 2007.
- Standaert, Malkin and Yung, "A Unified Framework for the Analysis of Side-Channel Key Recovery Attacks", EUROCRYPT 2009.
- Shannon, "A Mathematical Theory of Communication", Bell System Technical Journal, 1948.
- Cover and Thomas, *Elements of Information Theory*, 2nd ed., Wiley, 2006.
- NIST, FIPS 197, *Advanced Encryption Standard (AES)*.
