---
title: "Why Power Consumption Reveals Data: CMOS Switching, Hamming Weight and Hamming Distance Models"
slug: "why-power-leaks"
date: "2026-12-24"
updated: "2026-12-24"
description: "A CMOS chip draws current from its supply each time a node charges, so the power it consumes depends on the bits it processes. This chapter derives dynamic power from the inverter, builds the Hamming weight and Hamming distance leakage models, and finds where an AES implementation leaks."
tags: [hardware-security, side-channels, power-analysis, cmos, dynamic-power, hamming-weight, hamming-distance, aes, leakage-models]
series: "hardware-security"
series_order: 106
teaches: [hws-cmos-dynamic-power, hws-hw-and-hd-models, hws-data-dependent-power, hws-leakage-points-in-aes]
mentions: [hws-leakage-function, hws-aes-first-round-intermediate]
prerequisites: [mcu-timing-countermeasures, aes-inside-out]
merged_from: []
---

The previous part of the course studied what an attacker learns from time: how long an instruction, an interrupt or a bus transfer takes. This part studies a channel that remains when the timing is perfectly constant. A chip draws current from its supply, and the current at each moment depends on the bits its logic gates switch. A cipher that runs in exactly the same number of cycles for every key can still draw a little more current in a cycle in which many bits of a register change than in one in which few do, and that difference can be measured. Kocher, Jaffe and Jun published the first attacks built on it in 1999 (CRYPTO), recovering keys from smart cards by measuring their supply current.

This chapter explains where the current comes from, derives the formula for dynamic power from a single CMOS logic gate, and turns it into the two leakage models that every power attack uses: the Hamming weight of a value and the Hamming distance between two values. It then applies the models to AES, simulates traces from them, and ends with the assumptions behind the models and the circuit techniques that remove the dependence on data. All traces here are simulated from a stated model; no device is measured.

**Prerequisites:** [AES inside out](/aes-inside-out) for the rounds and for [the first-round intermediate](/aes-inside-out#first-round) $v = S(p \oplus k)$, and [timing countermeasures on microcontrollers](/mcu-timing-countermeasures) for the end of the timing part. The general idea of a [leakage function](/side-channel-fundamentals#leakage), the map from the data a device handles to what an observer sees, comes from the side-channel foundations.

## Where the current goes in a CMOS inverter {#cmos}

Almost every digital chip today is built in CMOS (complementary metal-oxide-semiconductor) logic. The simplest CMOS logic gate, the inverter, has two transistors. A PMOS transistor connects the output to the supply rail $V_{DD}$ and conducts when the input is 0. An NMOS transistor connects the output to ground and conducts when the input is 1. Exactly one of them conducts once the input has settled, so in a steady state no current flows from the supply to ground.

The output drives a load: the inputs of the logic gates that follow, the wire between them and the transistor's own junctions. Electrically, all of it behaves like a small capacitor $C$ between the output and ground. On a modern chip a typical node has a few femtofarads. Take $C = 10$ fF and $V_{DD} = 1$ V.

**Output rising from 0 to 1.** The PMOS turns on and the capacitor charges to $V_{DD}$. The charge that moves is $Q = C V_{DD} = 10$ fC, and all of it comes from the supply at voltage $V_{DD}$, so the supply delivers

$$
E = Q V_{DD} = C V_{DD}^2 = 10 \text{ fJ}.
$$

The capacitor ends up storing $\tfrac12 C V_{DD}^2 = 5$ fJ. The other 5 fJ is turned into heat in the resistance of the PMOS while the current flows. The split is exactly half and half, whatever the resistance, because the energy stored in a capacitor charged through any resistor from a fixed voltage is always half of what the source delivers.

**Output falling from 1 to 0.** The NMOS turns on and the capacitor empties into ground. The 5 fJ it stored is turned into heat in the NMOS, and the supply delivers nothing.

![Two copies of a CMOS inverter driving a 10 fF load capacitor at a 1 V supply. Left, the output rises: the PMOS is on and current flows from VDD through it into the capacitor; 10 fJ is taken from VDD, 5 fJ ends stored in the capacitor and 5 fJ heats the PMOS. Right, the output falls: the NMOS is on and the capacitor empties into ground; nothing is taken from VDD and the stored 5 fJ heats the NMOS.](figures/cmos-inverter.svg)

*Figure 1. A CMOS inverter with a 10 fF load. The supply pays only when the output rises; the energy is released as heat in two halves.*

So the supply current of a CMOS circuit is a train of short pulses, one for every node that rises. An output that keeps its value draws almost nothing. An output that changes draws a pulse when it rises and sends one into ground when it falls. Which nodes rise in a clock cycle depends on the values the circuit computes. That is the whole physical reason why power consumption reveals data.

## Dynamic power and the activity factor {#dynamic-power}

A chip has many nodes and runs at a clock frequency $f$. To get its average power, count how often nodes rise. The **activity factor** $\alpha$ of a node is the probability that it rises from 0 to 1 in a given clock cycle. Each rise costs $C V_{DD}^2$ from the supply, and there are $f$ cycles per second, so the average dynamic power of the node is

$$
P_{\text{dyn}} = \alpha\, C\, V_{DD}^2\, f .
$$

For a whole chip, $C$ becomes the total switched capacitance and $\alpha$ the average activity. This is the formula as Weste and Harris write it in *CMOS VLSI Design*.

Two values of $\alpha$ are worth knowing. A clock signal rises once in every cycle, so its $\alpha$ is 1. A data bit that takes a fresh random value every cycle rises only when it was 0 and becomes 1, which happens with probability $\tfrac12 \cdot \tfrac12 = \tfrac14$, so random data has $\alpha = 0.25$.

**A chip in numbers.** Suppose a small core has 10,000 switching nodes of 10 fF each, so $C = 100$ pF in total, an average activity of $\alpha = 0.1$, $V_{DD} = 1$ V and $f = 100$ MHz. Then

$$
\begin{aligned}
P_{\text{dyn}} &= 0.1 \times 100\ \text{pF} \times (1\ \text{V})^2 \times 100\ \text{MHz}\\
&= 1\ \text{mW},
\end{aligned}
$$

and the energy per cycle is $P/f = 10$ pJ.

The formula already tells an attacker and a designer three things. Power grows with the square of the supply voltage, which is why lowering $V_{DD}$ saves so much. It grows linearly with the clock frequency. And, most important for this course, it grows with the activity: a cycle in which more nodes rise costs more energy. The activity is set by the data.

> [!WARNING]
> Textbooks do not all define $\alpha$ the same way. Some count every transition, rises and falls, and then write $P = \tfrac12 \alpha C V_{DD}^2 f$, where the factor one half appears because only rises draw from the supply. With that convention, random data has $\alpha = 0.5$ and a clock has $\alpha = 2$. Both conventions give the same power; mixing them gives a factor of two error. Always check which one a source uses.

**Problem.** A 32-bit on-chip bus has 0.5 pF of wire capacitance per line, runs at $V_{DD} = 1.2$ V and carries a new random word every cycle at 50 MHz. What is the dynamic power of the bus, and how much energy does the supply deliver in a cycle in which the bus goes from all zeros to all ones?

> [!SOLUTION] Show solution
>
> 1. Random data has $\alpha = 0.25$ per line, and there are 32 lines:
>
>    $$
>    \begin{aligned}
>    P &= 32 \times 0.25 \times 0.5\ \text{pF}\\
>    &\quad \times (1.2\ \text{V})^2 \times 50\ \text{MHz}\\
>    &= 0.288\ \text{mW}.
>    \end{aligned}
>    $$
>
> 2. From all zeros to all ones, every line rises once, so the supply delivers $C V_{DD}^2$ per line:
>
>    $$
>    32 \times 0.5\ \text{pF} \times (1.2\ \text{V})^2 = 23.04\ \text{pJ}.
>    $$
>
> 3. In a cycle in which the bus keeps its value, no line rises and the bus draws nothing from the supply. The difference between these two cycles is entirely due to the data.

> [!DEEPER] Going deeper
> Dynamic power from charging capacitances is the largest part of a CMOS chip's power, and it is the part power attacks use, but there are two others. **Short-circuit power** flows during a transition, while the input is between the two thresholds and both transistors conduct briefly; it also depends on the data, since it occurs only when a node switches, and it occurs on falling as well as rising outputs. **Static (leakage) power** flows all the time through transistors that are nominally off. In nanometre processes the leakage current of a logic gate depends on its input values, so even static power depends on the data the circuit holds. Moradi showed in 2014 (CHES) that this data-dependent static current can be measured and exploited on FPGAs when the clock is stopped, an attack that needs no switching at all. Most of the published power attacks, and every model in this chapter, use the dynamic part.

<Quiz id="q3" />

## Hamming weight and Hamming distance {#hw-hd}

If every node of a circuit had the same capacitance, the energy of a cycle would be proportional to the number of nodes that rise. An attacker cannot see individual nodes, but a register or bus that carries a byte $v$ has one wire per bit, and two counts describe what happens on those wires.

> [!DEFINITION] Hamming weight and Hamming distance
> The **Hamming weight** $\mathrm{HW}(v)$ of a value $v$ is the number of its bits that are 1. The **Hamming distance** $\mathrm{HD}(a, b)$ between two values is the number of bit positions in which they differ, which is the Hamming weight of their XOR:
>
> $$
> \mathrm{HD}(a, b) = \mathrm{HW}(a \oplus b).
> $$

Take the first byte of the AES example in the standard, FIPS 197: plaintext byte $p = \mathtt{0x32}$ and key byte $k = \mathtt{0x2b}$. AddRoundKey gives $x = p \oplus k = \mathtt{0x19}$, and SubBytes gives $v = S(x) = \mathtt{0xd4}$. The program below computes the weights and two distances, and the distribution of the Hamming weight over all 256 byte values.

```python title="hw_hd.py"
from aes_ref import SBOX


def hw(v):                        # Hamming weight: the number of 1 bits
    return bin(v).count("1")


def hd(a, b):                     # Hamming distance: the number of bits that differ
    return hw(a ^ b)


p, k = 0x32, 0x2B                 # byte 0 of the FIPS 197 example plaintext and key
x = p ^ k                         # AddRoundKey output
v = SBOX[x]                       # SubBytes output
for name, val in (("p", p), ("k", k), ("x", x), ("v", v)):
    print(f"{name} = 0x{val:02x} = {val:08b}  HW = {hw(val)}")
print(f"HD(p, x) = {hd(p, x)}  HD(x, v) = {hd(x, v)}")

counts = [sum(hw(b) == w for b in range(256)) for w in range(9)]
mean = sum(w * c for w, c in enumerate(counts)) / 256
var = sum((w - mean) ** 2 * c for w, c in enumerate(counts)) / 256
print("bytes with HW 0..8:", counts)
print(f"mean HW = {mean}, variance = {var}")
```

```text id="hw-hd-out" output-of="hw_hd"
p = 0x32 = 00110010  HW = 3
k = 0x2b = 00101011  HW = 4
x = 0x19 = 00011001  HW = 3
v = 0xd4 = 11010100  HW = 4
HD(p, x) = 4  HD(x, v) = 5
bytes with HW 0..8: [1, 8, 28, 56, 70, 56, 28, 8, 1]
mean HW = 4.0, variance = 2.0
```

The module `aes_ref` is the pure-Python AES from [AES inside out](/aes-inside-out#reference), whose S-box is computed from its definition.

![Top: the byte v = 0xd4 as eight bit cells, most significant bit on the left, 1 1 0 1 0 1 0 0; the four cells holding 1 are shaded, so HW = 4. Bottom: a register holding x = 0x19 (0 0 0 1 1 0 0 1) is overwritten with v = 0xd4; arrows mark the five bit positions that change, so HD = 5, which equals HW(x xor v) = HW(0xcd).](figures/hw-hd.svg)

*Figure 2. Hamming weight counts the ones in one value; Hamming distance counts the bits that change between two values.*

Two results in the output are useful later. First, $\mathrm{HD}(p, x) = 4 = \mathrm{HW}(k)$. That is no accident: $p \oplus x = p \oplus p \oplus k = k$, so the distance between a plaintext byte and the same byte after AddRoundKey is always the weight of the key byte, whatever the plaintext. Second, the Hamming weight of a uniformly random byte is a sum of eight independent bits, each 1 with probability one half, so it follows a binomial distribution: the counts 1, 8, 28, 56, 70, 56, 28, 8, 1 are the binomial coefficients $\binom{8}{w}$. Its mean is $8 \cdot \tfrac12 = 4$ and its variance is $8 \cdot \tfrac12 \cdot \tfrac12 = 2$. More than a quarter of all bytes, 70 of 256, have weight exactly 4, and only one byte each has weight 0 or 8. The variance of the weight is the signal variance in the [SNR examples](/side-channel-fundamentals#snr) of the side-channel foundations.

<Quiz id="q1" />

<Quiz id="q2" />

## Which model fits which circuit {#which-model}

A **leakage model** predicts the data-dependent part of the power from a value the device handles. The two standard models are

$$
\begin{aligned}
L_{\text{HW}} &= a \cdot \mathrm{HW}(v) + b,\\
L_{\text{HD}} &= a \cdot \mathrm{HD}(v_{\text{old}}, v) + b,
\end{aligned}
$$

where $a$ is a gain (energy per bit), $b$ collects everything that does not depend on $v$, and noise is added on top. This is the sample model $t = a\,L(v) + w$ of [leakage functions](/side-channel-fundamentals#leakage), with the constant part of $w$ written out as $b$. Which one fits depends on how the circuit moves the value.

**Registers: Hamming distance.** A register keeps its old value $v_{\text{old}}$ until a clock edge loads the new value $v$. Only the bits that differ change, so the energy of that clock edge depends on $\mathrm{HD}(v_{\text{old}}, v)$. Why count falling bits as well as rising ones, when Figure 1 showed that only rises draw from the supply? Because a flip-flop is not a single node. It contains internal nodes and usually drives both $Q$ and its complement $\overline{Q}$, so when a bit changes in either direction, one of each complementary pair rises. Each changed bit therefore costs roughly one rise, and bits that keep their value cost almost nothing. With our 10 fF and 1 V, a register byte in which 5 bits change draws about 50 fJ more than one in which nothing changes.

**Precharged buses: Hamming weight.** Many buses, particularly the data buses between memory and the register file in microcontrollers, are precharged: in the first half of each cycle every line is driven to a known value, and in the second half the transferred value is placed on it. If the lines are precharged to 0, the number of lines that rise is exactly the number of ones in the value, so the energy depends on $\mathrm{HD}(\mathtt{0x00}, v) = \mathrm{HW}(v)$. The Hamming weight model is the Hamming distance model with a reference state of zero.

If the lines are precharged to 1 instead, the lines that fall are the zeros of $v$, and the energy depends on $8 - \mathrm{HW}(v)$. The Hamming weight model still describes the leak exactly, but with a negative gain: more ones in the value means less power. An attack that looks only for positive relations would miss it, so attacks rank guesses by the size of the relation, ignoring its sign.

**An unknown reference.** Brier, Clavier and Olivier proposed in 2004 (CHES) that a value overwrites some reference state $R$, which may be unknown but is the same in every run, so the leak is $\mathrm{HD}(R, v)$. When $R = 0$ this is the Hamming weight model. When $R$ is a constant with a few one bits, the Hamming weight model still works, only less well, as [correlation power analysis](/correlation-power-analysis#model-choice) computes. When the reference is a value that changes from run to run, such as the previous content of a register, the attacker must predict it too, and the Hamming distance model is the only one that works.

Which model to use depends on the circuit that handles the value, and the cipher plays no part in the choice. Software on a microcontroller usually leaks the Hamming weight of values that cross the data bus and the Hamming distance of register overwrites. A hardware AES core usually leaks the Hamming distance of its state register from one round to the next. In practice an evaluator tries both and keeps whichever explains the traces better.

<Quiz id="q4" />

<Quiz id="q5" />

## From bits to a power trace {#data-dependent}

An oscilloscope on the supply line records a **trace**: the power (or the supply current, which is proportional to it) sampled many times per clock cycle while the device works. Mangard, Oswald and Popp split the power of each sample of a trace into four parts:

$$
P_{\text{total}} = P_{\text{op}} + P_{\text{data}} + P_{\text{noise}} + P_{\text{const}} .
$$

$P_{\text{op}}$ depends on which operation runs (a table lookup draws more than an XOR), $P_{\text{data}}$ depends on the values processed, which is what the leakage models describe, $P_{\text{noise}}$ is electronic noise, and $P_{\text{const}}$ is everything else. The operation-dependent part lets one read the program's structure from a single trace, which [simple power analysis](/simple-power-analysis) uses. The data-dependent part is small. In the small core of the [dynamic power section](#dynamic-power) one cycle costs 10 pJ, and a byte register in which all 8 bits change costs about 80 fJ more than one in which none do, so the data of that byte moves the energy of the cycle by at most 0.8%, or 0.1% per bit. Every other operation in the same cycle adds its own changing activity, which acts as extra noise (the [switching noise](/side-channel-fundamentals#snr) of the side-channel foundations). Measuring such small effects needs many traces, which is why [the measurement chapter](/power-measurement-setups#averaging) is about averaging and alignment.

**A simulated device.** The program below simulates a byte-wide processor running the first round of AES (AddRoundKey and SubBytes) on the 16 key bytes of the standard's example key. For each key byte it performs five operations and gives one sample per operation:

1. load $p$ over a bus precharged to 0, leaking $\mathrm{HW}(p)$;
2. load $k$ the same way, leaking $\mathrm{HW}(k)$;
3. XOR $k$ into the register that holds $p$, leaking $\mathrm{HD}(p, x) = \mathrm{HW}(k)$;
4. read $v = S(x)$ from the S-box table over the bus, leaking $\mathrm{HW}(v)$;
5. write $v$ into the register that holds $x$, leaking $\mathrm{HD}(x, v)$.

Each sample is a base value for its operation (the $P_{\text{op}}$ part) plus the leak with gain 1 plus Gaussian noise with standard deviation 1, and the random generator has a fixed seed, so every run gives the same traces. The helper module `leakage` is smaller than the module of the same name in [the side-channel foundations](/side-channel-fundamentals#snr): it takes the S-box from `aes_ref` and adds the example key.

```python title="traces.py"
import numpy as np
from leakage import SBOX, HW, KEY

BASE = np.array([6.0, 6.0, 4.0, 8.0, 3.0])   # load p, load k, xor, lookup, write
SIGMA, N = 1.0, 2000                         # noise standard deviation, traces


def leak(p, k):
    """Data part of the five samples: HW for bus transfers, HD for register writes."""
    x = p ^ k
    v = SBOX[x]
    return np.stack([HW[p], HW[k] * np.ones_like(p), HW[p ^ x], HW[v], HW[x ^ v]], axis=-1)


rng = np.random.default_rng(2026)            # fixed seed: the same traces on every run
pts = rng.integers(0, 256, (N, 16))          # N random plaintexts of 16 bytes
T = (BASE + leak(pts, KEY)).reshape(N, 80) + rng.normal(0.0, SIGMA, (N, 80))
print("trace 0, byte 0:", " ".join(f"{t:.2f}" for t in T[0, :5]))
print("average, byte 0:", " ".join(f"{t:.2f}" for t in T[:, :5].mean(axis=0)))

x = pts[:, 0] ^ KEY[0]
v = SBOX[x]
print("class            ", " ".join(f"{c:5d}" for c in range(9)))
for label, j, g in (("lookup by HW(v)  ", 3, HW[v]), ("write by HD(x, v)", 4, HW[x ^ v]),
                    ("write by HW(v)   ", 4, HW[v])):
    print(label, " ".join(f"{T[g == c, j].mean():5.2f}" if (g == c).any() else "    -"
                         for c in range(9)))
```

<details><summary>Full program</summary>

```python title="leakage.py" id="leakage-full"
"""The AES S-box and Hamming weights as numpy tables, and the FIPS 197 example key."""
import numpy as np
from aes_ref import SBOX as _SBOX

SBOX = np.array(_SBOX)                                   # S-box computed from its definition in aes_ref
HW = np.array([bin(v).count("1") for v in range(256)])   # Hamming weight of every byte
KEY = np.array(list(bytes.fromhex("2b7e151628aed2a6abf7158809cf4f3c")))   # FIPS 197 example key
assert SBOX[0x00] == 0x63 and SBOX[0x53] == 0xED         # two entries of the FIPS 197 table
```

</details>

```text id="traces-out" output-of="traces"
trace 0, byte 0: 11.16 9.39 8.11 9.16 5.52
average, byte 0: 9.93 10.00 7.98 12.06 7.08
class                 0     1     2     3     4     5     6     7     8
lookup by HW(v)    6.93  9.13 10.06 11.04 12.07 13.01 13.93 15.02 16.22
write by HD(x, v)     -  4.17  5.09  6.00  7.01  8.01  9.07 10.27     -
write by HW(v)     6.22  6.80  7.05  7.03  7.04  7.24  7.17  6.77  5.57
```

A single trace is hard to read: the noise is as large as a one-bit change. The average over all 2000 traces is clearer, as Figure 3 shows. The samples that depend on the random plaintext average out to their base value plus 4, the mean Hamming weight of a random byte: 9.93 for the load of $p$ (base 6), 12.06 for the lookup (base 8) and 7.08 for the write (base 3). The samples that depend only on the key do not average out. The load of $k$ gives 10.00, which is its base 6 plus $\mathrm{HW}(\mathtt{0x2b}) = 4$, and the XOR gives 7.98, its base 4 plus the same 4. Across the 16 key bytes these samples go up and down with the weight of each key byte.

![Sample value against sample index 0 to 19 for the simulated first AES round, five samples per key byte, first four key bytes. Grey: trace 0. Red: the average of the 2000 traces. The average repeats a five-sample pattern for each key byte; its load-key and xor samples go up and down with the Hamming weight of each key byte, while the samples that depend on the plaintext settle near their base value plus 4.](figures/trace.svg)

*Figure 3. One simulated trace and the average of 2000. Averaging removes the noise and the plaintext-dependent part, and leaves the operations and the weights of the key bytes.*

The weight of a key byte is worth little on its own: 70 of the 256 bytes share the weight 4. It is also the same in every trace, so it cannot be tested against changing inputs. The other rows of the output show the useful leak. Sort the traces into classes by the predicted value and average the sample within each class. At the lookup sample, the class averages grouped by $\mathrm{HW}(v)$ rise by about one unit per class, from 6.93 for weight 0 to 16.22 for weight 8: the gain of the simulation. At the write sample, grouping by $\mathrm{HD}(x, v)$ gives the same clean staircase, from 4.17 to 10.27. Grouping the same write sample by $\mathrm{HW}(v)$ gives class averages that hardly move, between 5.57 and 7.24, because a register overwrite does not leak the weight of the new value.

![Three lines over the class value 0 to 8 for the 2000 simulated traces, key byte 0. The lookup sample grouped by HW(v) rises by about one unit per class. The write sample grouped by HD(x, v) also rises by about one unit per class, over classes 1 to 7. The same write sample grouped by HW(v) stays almost flat near 7.](figures/class-means.svg)

*Figure 4. Class averages of two samples. The right model gives a straight line with the slope of the gain; the wrong model gives an almost flat one.*

Two details of the output deserve a comment. The class of weight 0 for the write by $\mathrm{HD}(x, v)$ is empty, and so is the class of weight 8. The AES S-box was designed with no fixed point, $S(x) \ne x$, and no opposite fixed point, $S(x) \ne x \oplus \mathtt{0xff}$, so a byte and its S-box output always differ in at least 1 and at most 7 bits. And the class averages are computed with the correct key byte, as an evaluator who knows the key would do. An attacker who does not know the key computes them for every guess and keeps the guess whose staircase is steepest, which is exactly [difference of means](/differential-power-analysis) and [correlation power analysis](/correlation-power-analysis).

## Where AES leaks {#aes-leaks}

Every intermediate value of AES is processed by some circuit, and so every one leaks in some way. A value is useful to an attacker only if it depends on a small part of the key and on data the attacker knows, so that each guess for that small part predicts the leak in every trace. In AES these points are few.

![Top: the first round for byte 0 of the standard's example on a byte-wide processor. The plaintext byte 0x32 and key byte 0x2b are loaded, XORed into x = 0x19, sent through the S-box to v = 0xd4 and on to MixColumns. Notes on the right give what each step leaks: HW(p) = 3 and HW(k) = 4 for the loads, HW(x) = 3 and HD(p, x) = 4 for the XOR, HW(v) = 4 and HD(x, v) = 5 for the S-box output, which is highlighted as the usual target, and the xtime results of MixColumns. Bottom: in a round-based hardware core, byte 1 of the state register changes from 0x40 to 0x25 in the last round, so 4 bits flip.](figures/aes-leak-points.svg)

*Figure 5. Leakage points of AES. The S-box output of the first round in software and the state register in the last round of a hardware core are the usual targets.*

**First round, in software.** Going down Figure 5:

- The loads of $p$ and $k$ leak $\mathrm{HW}(p)$, which the attacker knows anyway, and $\mathrm{HW}(k)$, which is constant.
- The XOR output $x = p \oplus k$ depends on one key byte and the plaintext, so its weight $\mathrm{HW}(x)$ is a usable leak. It is a poor target, though: a guess that differs from the key in one bit predicts almost the same weights, and the guess with every bit flipped predicts exactly the reversed ones, as [AES inside out](/aes-inside-out#first-round) shows. The register overwrite $p \to x$ leaks $\mathrm{HD}(p, x) = \mathrm{HW}(k)$, a constant again.
- The S-box output $v = S(p \oplus k)$ is the classic target. It depends on one key byte, 256 guesses, and the nonlinearity of the S-box makes the predictions of wrong guesses look unrelated to the right one. On a microcontroller it leaks as $\mathrm{HW}(v)$ when it crosses the data bus and as $\mathrm{HD}(x, v)$ when it overwrites $x$, and the attacker can predict both from a key guess.
- MixColumns mixes four S-box outputs. Its intermediate results, for instance the doubled byte $\mathrm{xtime}(v)$, still depend on one key byte, so they give further samples for the same guess. Its final outputs depend on four key bytes, $2^{32}$ guesses, which is too many to test one by one.

**Last round, in hardware.** A round-based hardware AES core keeps the 16-byte state in one register and computes one round per clock cycle. Every clock edge overwrites the register, so the core leaks the Hamming distance between consecutive states. The first round is awkward to attack this way: the register first holds $p \oplus k^{(0)}$, and the next clock edge overwrites it with the output of round 1, which has passed through MixColumns and AddRoundKey, so each of its bytes depends on four key bytes and a byte of the next round key, far too many to guess at once. The last round is easy, because the final value is the ciphertext $c$, which the attacker sees. The last round has no MixColumns, so each ciphertext byte depends on one byte of the state $s$ before the round and one byte of the last round key $k^{(10)}$:

$$
c_{d} = S(s_j) \oplus k^{(10)}_{d},
$$

where ShiftRows moves byte $j$ of the state to position $d$. A guess for $k^{(10)}_d$ gives $s_j = S^{-1}(c_d \oplus k^{(10)}_d)$, and the predicted leak of register byte $j$ is $\mathrm{HD}(s_j, c_j)$. The ciphertext byte that reveals $s_j$ and the one that overwrites it are different bytes, and an attack that forgets ShiftRows predicts the wrong flips.

The program runs the standard's example through the reference AES and checks this for register byte 1, which sits in row 1, column 0. ShiftRows moves row 1 one place to the left, so byte 1 goes to column 3, position 13.

```python title="last_round.py"
from aes_ref import encrypt, expand_key, INV_SBOX, hexs

key = bytes.fromhex("2b7e151628aed2a6abf7158809cf4f3c")   # FIPS 197 example
pt = bytes.fromhex("3243f6a8885a308d313198a2e0370734")
steps = []
c = encrypt(pt, key, steps)
s = steps[-1][0]                       # state register at the start of round 10
k10 = expand_key(key)[10]
print("s   =", hexs(s))
print("k10 =", hexs(k10))
print("c   =", hexs(c))
hd = [bin(a ^ b).count("1") for a, b in zip(s, c)]
print("HD per register byte:", hd, "total:", sum(hd))

j = 1                                  # register byte 1: row 1, column 0
r, col = j % 4, j // 4
dest = r + 4 * ((col - r) % 4)         # ShiftRows moves byte j to position dest
print(f"byte {j} moves to position {dest}")
for g in (k10[dest], k10[dest] ^ 0x02):   # the true key byte and one wrong guess
    s_j = INV_SBOX[c[dest] ^ g]        # undo AddRoundKey and SubBytes
    print(f"guess 0x{g:02x}: s_{j} = 0x{s_j:02x}, predicted HD = {bin(s_j ^ c[j]).count('1')}")
print(f"true s_{j} = 0x{s[j]:02x}")
```

```text id="last-round-out" output-of="last_round"
s   = eb 40 f2 1e 59 2e 38 84 8b a1 13 e7 1b c3 42 d2
k10 = d0 14 f9 a8 c9 ee 25 89 e1 3f 0c c8 b6 63 0c a6
c   = 39 25 84 1d 02 dc 09 fb dc 11 85 97 19 6a 0b 32
HD per register byte: [4, 4, 5, 2, 5, 5, 3, 7, 5, 3, 4, 3, 1, 4, 3, 3] total: 61
byte 1 moves to position 13
guess 0x63: s_1 = 0x40, predicted HD = 4
guess 0x61: s_1 = 0x9e, predicted HD = 6
true s_1 = 0x40
```

With the correct key byte $\mathtt{0x63}$ the attacker reconstructs $s_1 = \mathtt{0x40}$ from $c_{13} = \mathtt{0x6a}$, and predicts that 4 bits of register byte 1 flip, which is what happens. The wrong guess $\mathtt{0x61}$ predicts 6. One encryption cannot tell the two apart, since a real measurement sees all 61 flips of the register at once together with noise, but over many ciphertexts the correct guess predicts a leak that rises and falls with the measured power, and the wrong guesses do not. The invertible key schedule then turns the last round key into the AES key.

Two further cases complete the picture. A hardware core that computes the S-box in combinational logic leaks inside that logic as well, but not as a clean function of one value, for reasons the next section gives. And an implementation with T-tables, which merges SubBytes and MixColumns into 32-bit lookups, leaks the Hamming weight of each 32-bit table entry, which still depends on one key byte.

<Quiz id="q6" />

## How far the models can be trusted {#model-limits}

The Hamming weight and Hamming distance models are approximations. They rest on assumptions that real circuits meet only roughly:

1. Every bit has the same gain. Real wires differ in length and load, so some bits weigh more than others.
2. A rising bit and a falling bit cost the same, and a bit that keeps its value costs nothing.
3. Bits do not interact. Coupling between neighbouring wires makes the cost of one bit depend on its neighbours.
4. Each signal changes at most once per cycle. In combinational logic, inputs arrive at different times, and outputs can switch several times before they settle. These extra transitions, called **glitches**, depend on the data and on the timing of every input.
5. The leak is a linear function of the bits plus independent Gaussian noise.

The first two assumptions can be tested on all 256 byte values at once, without noise. The program below uses the correlation coefficient, the standard measure of how well one quantity follows a linear function of another: $+1$ for a perfect increasing line, $-1$ for a perfect decreasing one and 0 for no linear relation.

```python title="models.py"
import numpy as np
from leakage import SBOX, HW

x = np.arange(256)                                  # every byte value once: exact, no noise
bits = (x[:, None] >> np.arange(8)) & 1             # 256 x 8 matrix of bits
corr = lambda a, b: np.corrcoef(a, b)[0, 1]

beta = np.array([1, 1, 1, 1, 1, 1, 1, 3])           # bit 7 drives three times the load
print(f"unequal weights:  corr(HW, leak) = {corr(HW, bits @ beta):.4f}")
print(f"bus precharged to 1s: corr(HW, 8 - HW) = {corr(HW, 8 - HW):.4f}")

v = SBOX[x]                                         # register overwritten: x, then v = S(x)
rise = HW[~x & v & 0xFF]                            # bits that go 0 -> 1
fall = HW[x & ~v & 0xFF]                            # bits that go 1 -> 0
print(f"register, HW(v) model: corr = {corr(HW[v], rise + fall):+.4f}")
print(f"register, HD model:    corr = {corr(HW[x ^ v], rise + fall):+.4f}")
print(f"rise costs 1, fall 0.5:  HD model corr = {corr(HW[x ^ v], rise + 0.5 * fall):.4f}")

C = 10.0                                            # fJ per rising rail (10 fF at 1 V)
for eps in (0.0, 0.05):                             # extra load on every false rail
    e = C * (bits + (1 - bits) * (1 + eps)).sum(axis=1)   # one rail of each pair rises
    print(f"dual rail, mismatch {eps:.2f}: {e.min():.1f} to {e.max():.1f} fJ")
m_mean = np.array([HW[v ^ x].mean() for v in range(256)])   # mean over all masks m
print(f"masked byte: E[HW(v ^ m)] from {m_mean.min()} to {m_mean.max()}")
```

```text id="models-out" output-of="models"
unequal weights:  corr(HW, leak) = 0.8839
bus precharged to 1s: corr(HW, 8 - HW) = -1.0000
register, HW(v) model: corr = -0.0058
register, HD model:    corr = +1.0000
rise costs 1, fall 0.5:  HD model corr = 0.9100
dual rail, mismatch 0.00: 80.0 to 80.0 fJ
dual rail, mismatch 0.05: 80.0 to 84.0 fJ
masked byte: E[HW(v ^ m)] from 4.0 to 4.0
```

If one bit of a bus drives three times the load of the others, the Hamming weight model still follows the leak with a correlation of 0.8839. For uniformly random bytes and bit gains $\beta_i$, the exact value is

$$
\rho = \frac{\sum_i \beta_i}{\sqrt{8 \sum_i \beta_i^2}} = \frac{10}{\sqrt{128}} \approx 0.884 ,
$$

because each bit has variance one quarter and the bits are independent. A model with the wrong weights loses some strength but keeps working, which is why the simple Hamming weight model is so widely used. If rises cost twice as much as falls, the Hamming distance model still reaches 0.9100. The precharged-to-ones bus gives $-1$, a perfect relation with a negative sign. The real failure is the wrong kind of model: for a register that is overwritten, the weight of the new value has a correlation of $-0.0058$ with the leak, which is no relation at all, while the distance model is exact. The last three lines of the output belong to the countermeasures of the next section.

Glitches break the models in a different way. In a hardware S-box built from logic gates, the number of transitions in a cycle depends on the input value, on the previous value and on the delays of every path, so it is not a function of any single intermediate. A fixed model can still capture part of it, but the precise leak can only be found by simulating the netlist with its delays or by measuring the device. Glitches are also why masking schemes that are secure on paper can leak in hardware, as [masking in hardware](/masking-in-hardware) explains. Electromagnetic emanations come from the same currents but depend on where they flow, so a probe close to one part of the chip sees mostly that part; [electromagnetic analysis](/electromagnetic-analysis) builds on this. When no simple model fits, [template attacks](/template-and-profiled-attacks) measure the leak of every value on a copy of the device instead of assuming it.

<Quiz id="q7" />

## Removing the data dependence {#defences}

Every countermeasure against power analysis attacks one of the steps in this chapter: the physical dependence of power on data, or the attacker's ability to predict the leak.

**Constant activity: dual-rail precharge logic.** If every bit is carried on two wires, $b$ and $\bar b$, and both wires are precharged to 0 before every evaluation, then in every evaluation exactly one wire of each pair rises. A byte then always costs 8 rises, whatever its value. Tiri and Verbauwhede described a standard-cell version of this idea, wave dynamic differential logic, in 2004 (DATE). The dual-rail lines of the program in the previous section show the effect: with balanced rails, every byte costs 80.0 fJ. The cost is at least twice the wires and logic gates, a precharge phase in every cycle, and constant power at the level of the worst case. The protection depends on balance. If every false rail carries 5% more load than its true rail, the energy ranges from 80.0 to 84.0 fJ, still a function of $\mathrm{HW}(v)$ with a gain of 0.5 fJ per bit, one twentieth of the unprotected 10 fJ. A smaller leak needs more traces to exploit, but it is still a leak. Dual-rail logic, together with shuffling, random delays and noise generators, belongs to the hiding countermeasures of [a later chapter](/hiding-countermeasures#dual-rail).

**Unpredictable values: masking.** Masking leaves the physics alone and changes the values instead. The device never handles $v$ directly; it handles $v \oplus m$ for a fresh random mask $m$ in every run. Averaged over the masks, the weight of the masked value is 4.0 for every $v$, as the last line of that program's output shows, so the leak no longer depends on $v$ in the way the models predict. Masking has its own costs (random numbers, extra computation, care with glitches) and its own attacks, which combine two leakage points. [Masking in software](/masking-in-software#shares) starts that story.

**Evaluation.** A countermeasure is judged by measuring or simulating the protected device: whether a leakage test such as [TVLA](/leakage-assessment-tvla) still finds a difference between fixed and random inputs, and how many traces the best known attack needs, compared with the unprotected device and with the area, power and speed the protection costs.

## A last exercise {#exercise}

In the round-based core of the AES example, consider register byte 6 in the last round. Which ciphertext byte and which byte of the last round key does an attacker need to predict its flips, and how many bits does the correct key byte predict will flip?

> [!SOLUTION] Show solution
>
> 1. Byte 6 sits in row $6 \bmod 4 = 2$ and column $\lfloor 6/4 \rfloor = 1$. ShiftRows moves row 2 two places to the left, so the byte goes to column $(1 - 2) \bmod 4 = 3$, which is position $2 + 4 \cdot 3 = 14$.
> 2. The attacker therefore guesses $k^{(10)}_{14}$ and uses $c_{14} = \mathtt{0x0b}$. With the correct guess $\mathtt{0x0c}$,
>
>    $$
>    \begin{aligned}
>    s_6 &= S^{-1}(\mathtt{0x0b} \oplus \mathtt{0x0c})\\
>    &= S^{-1}(\mathtt{0x07}) = \mathtt{0x38}.
>    \end{aligned}
>    $$
>
> 3. The register byte is overwritten by $c_6 = \mathtt{0x09}$, so the predicted leak is
>
>    $$
>    \mathrm{HD}(\mathtt{0x38}, \mathtt{0x09}) = \mathrm{HW}(\mathtt{0x31}) = 3,
>    $$
>
>    which matches the entry for byte 6 in the list of flips the program printed.

The next chapter, [how power is measured](/power-measurement-setups), turns these femtojoules into a voltage an oscilloscope can record, and shows how averaging and alignment make a 0.1% effect visible.

## Sources {#sources}

- Weste and Harris, *CMOS VLSI Design: A Circuits and Systems Perspective*, 4th edition, Addison-Wesley (the power chapter: dynamic, short-circuit and static power, the activity factor).
- Mangard, Oswald and Popp, *Power Analysis Attacks: Revealing the Secrets of Smart Cards*, Springer, 2007 (chapters 3 and 4: CMOS power, the Hamming weight and Hamming distance models, the parts of a power trace).
- Brier, Clavier and Olivier, "Correlation Power Analysis with a Leakage Model", CHES 2004 (the Hamming distance model with a reference state).
- Kocher, Jaffe and Jun, "Differential Power Analysis", CRYPTO 1999.
- Tiri and Verbauwhede, "A Logic Level Design Methodology for a Secure DPA Resistant ASIC or FPGA Implementation", DATE 2004.
- Moradi, "Side-Channel Leakage through Static Power: Should We Care about in Practice?", CHES 2014.
- NIST, FIPS 197, *Advanced Encryption Standard* (the example plaintext, key, round keys and S-box).
