---
title: "Power Leaks Without a Probe: Energy Counters, On-Chip Sensors and Multi-Tenant FPGAs"
slug: "software-visible-power-channels"
date: "2026-12-24"
updated: "2026-12-24"
description: "Power analysis used to need a probe on the board. This chapter shows how software reads power from energy counters, how a ring oscillator built in FPGA logic becomes a voltmeter for its neighbours, and which defences close these channels and what they cost."
tags: [hardware-security, side-channels, power-analysis, rapl, platypus, collide-power, fpga, ring-oscillator, multi-tenant]
series: "hardware-security"
series_order: 119
teaches: [hws-energy-counter-channel, hws-on-chip-voltage-sensors, hws-remote-power-defences]
mentions: [hws-cpa, hws-frequency-scaling-channel, hws-hw-and-hd-models, hws-cmos-dynamic-power, hws-trace-filtering-and-averaging, hws-zero-stepping, hws-mds-class, hws-snr, hws-boolean-masking, hws-puf-types]
prerequisites: [hiding-countermeasures]
merged_from: []
---

Every attack in this part so far has assumed a [shunt resistor](/power-measurement-setups#chain) or an [electromagnetic probe](/electromagnetic-analysis#localisation) on the victim's board and an oscilloscope beside it. That kept power analysis in the laboratory and made servers, laptops and cloud machines look safe, since nobody probes a machine in a data centre.

The assumption fails as soon as the chip measures its own power. Modern processors meter their energy for power management, and for years they let ordinary programs read the meter. An FPGA shared by several customers lets each customer build circuits whose speed depends on the supply voltage, and that voltage sags when a neighbour's logic switches. In both cases the probe is inside the chip, and the attacker reaches it with software.

This chapter covers energy counters and the PLATYPUS attacks, the Collide+Power leak, and voltage sensors on multi-tenant FPGAs, each checked on a small simulated model, and then the defences and their costs. No real processor or FPGA is measured here.

**Prerequisites:** [Correlation power analysis](/correlation-power-analysis) for the attack and its [noise floor](/correlation-power-analysis#noise-floor), the [Hamming weight and distance models](/why-power-leaks#hw-hd), [averaging repeated captures](/power-measurement-setups#averaging), and [hiding countermeasures](/hiding-countermeasures), whose noise and filtering ideas return here as defences.

## Energy counters: a power meter software can read {#energy-counters}

Intel added Running Average Power Limit (RAPL) with the Sandy Bridge generation so that control loops could adjust the clock frequency to keep the average power below configured limits. Those loops need measurements.

RAPL reports energy in several domains: the package (the whole socket), PP0 (the cores), PP1 (on client parts, a device in the uncore such as the integrated graphics), DRAM, and on newer parts PSys for the whole system-on-chip. Each domain has an energy status register that counts upward. The register holds a 32-bit count, and one count is worth a fixed energy unit that another register announces as $2^{-\mathrm{ESU}}$ joules. Intel documents the default as $\mathrm{ESU} = 16$, so one count is

$$
2^{-16}\ \text{J} \approx 15.3\ \mu\text{J}.
$$

Suppose a program reads the core counter as 1,000,000, waits 50 µs, and reads 1,000,164. The cores used 164 counts, which is

$$
\begin{aligned}
E &= 164 \times 2^{-16}\ \text{J} \approx 2.50\ \text{mJ},\\
P &= \frac{2.50\ \text{mJ}}{50\ \mu\text{s}} \approx 50.0\ \text{W}.
\end{aligned}
$$

The counter wraps around after $2^{32}$ counts, which at the default unit is $2^{32} \times 2^{-16} = 65{,}536$ J, or about 22 minutes at 50 W. A reader therefore computes the difference modulo $2^{32}$, so a reading of 200 after a reading close to $2^{32}$ still gives the right energy.

![A victim process and an attacker process run on different cores of one processor. Both draw current from the shared supply. An energy meter integrates the energy and publishes it every 50 microseconds as a staircase of whole counts. The attacker reads the published count before and after a window and subtracts, so each reading is one number per window.](figures/counter-channel.svg)

*Figure 1. An energy counter as a side channel. The victim's operations change the energy that the meter integrates; the attacker sees only whole counts, one update per window.*

**How often it updates.** Intel documents an update interval of about 1 ms. When the PLATYPUS authors measured it, the package and DRAM counters did update every 1000 µs, but the core counter updated every 50 µs, which is 20 kHz, and the core voltage reported in another register updated every 150 µs. A 50 µs window at a 4 GHz clock spans 200,000 cycles, so one reading is the sum of everything every core did in that time.

**Who could read it.** The registers are model-specific registers, readable only in ring 0. Linux's power-capping framework, powercap, exposes them as files under sysfs (`energy_uj`, in microjoules) for monitoring tools, and until November 2020 those files were readable by every user. AMD processors since Zen have similar counters, which another Linux driver exposed.

<Quiz id="q1" />

## Why a coarse counter still leaks {#coarse-counter}

If a victim's operand has many 1-bits instead of few, the extra energy in a 50 µs window may be a tenth of a count, far below what one reading can show. Two effects turn that tenth of a count into a measurable signal.

The first is repetition. If the victim's operation runs $R$ times inside the window, its data-dependent part grows $R$ times while the counter's resolution stays the same, which is why attacks on encryption have the victim encrypt a large buffer with one key.

The second is averaging with a random start. A reading shows only whole counts, so a window whose true energy is 163.84 counts reads either 163 or 164. If the window starts at a random point inside a count, the reading is 164 with probability 0.84 and 163 with probability 0.16, and its mean is exactly 163.84. The random starting point acts as dither: each reading is coarse, but its expected value equals the true energy, and averaging many readings recovers fractions of a count. Background activity adds noise of its own, which averages down as $1/\sqrt n$ over $n$ readings.

The program below models a counter with the default unit and a 50 µs update. Everything else on the chip draws 50 W, which is 163.84 counts per window, with a noise of 3 counts per window. When the victim's operand has many 1-bits, the window uses 0.1 count more, about 31 mW on top of 50 W. The program compares the two classes with Welch's $t$-statistic, the same test that [leakage assessment](/leakage-assessment-tvla#fixed-random) uses with the threshold 4.5.

```python title="counter.py"
"""An energy counter read by software: whole counts, one update every 50 us (simulated, seed 2026)."""
import numpy as np

UNIT, WINDOW, P_BG = 2.0 ** -16, 50e-6, 50.0   # joules per count, seconds per update, watts of background
SIGMA, DELTA = 3.0, 0.1   # background noise and the victim's data effect, both in counts per window
rng = np.random.default_rng(2026)

def readings(n, extra, noise=SIGMA, phase=True, filt=0.0):
    true = P_BG * WINDOW / UNIT + extra + rng.normal(0, noise, n)
    start = rng.random(n) if phase else np.zeros(n)          # where the window starts inside one count
    return np.floor(start + true) + rng.normal(0, filt, n)   # whole counts, plus any filter noise

def compare(name, lo, hi):
    t = (hi.mean() - lo.mean()) / np.sqrt(lo.var(ddof=1) / len(lo) + hi.var(ddof=1) / len(hi))
    print(f"{name}: means {lo.mean():.3f} and {hi.mean():.3f}, Welch t = {t:.1f}")

n = 50_000
lo, hi = readings(n, 0.0), readings(n, DELTA)
print("first readings, few 1-bits: ", lo[:8].astype(int))
print("first readings, many 1-bits:", hi[:8].astype(int))
compare(f"{n} readings each", lo, hi)
print("no noise, fixed start:", readings(4, 0.0, 0.0, False).astype(int), readings(4, DELTA, 0.0, False).astype(int))
compare("filter noise 9", readings(n, 0.0, filt=9.0), readings(n, DELTA, filt=9.0))
compare("filter noise 9, ten times the readings", readings(10 * n, 0.0, filt=9.0), readings(10 * n, DELTA, filt=9.0))
```

```text id="counter-out" output-of="counter"
first readings, few 1-bits:  [162 165 158 168 166 163 163 165]
first readings, many 1-bits: [166 158 166 160 160 165 166 167]
50000 readings each: means 163.837 and 163.946, Welch t = 5.7
no noise, fixed start: [163 163 163 163] [163 163 163 163]
filter noise 9: means 163.850 and 163.915, Welch t = 1.1
filter noise 9, ten times the readings: means 163.849 and 163.947, Welch t = 5.1
```

No single reading reveals the class: the first eight readings of each class overlap completely. Their means, over 50,000 readings each, differ by about 0.1 count, and $t = 5.7$ clears the threshold. The fourth line shows why the random start matters. Without noise and with every window starting at the same point, both classes read 163 every time, because 163.84 and 163.94 have the same whole part, and no amount of averaging separates them.

**How many readings.** Each reading has variance $\sigma^2 + \tfrac16$: the background noise plus the rounding, which for a randomly started window averages $p(1-p)$ over a uniformly distributed fraction $p$, and that average is $\tfrac16$. To reach $t = z$ with $n$ readings per class and a difference $\delta$,

$$
n = 2\left(\frac{z\,\sqrt{\sigma^2 + 1/6}}{\delta}\right)^{2},
$$

which for $\sigma = 3$, $\delta = 0.1$ and $z = 4.5$ gives about 37,100 readings per class, about 1.9 seconds of 50 µs windows. The last two lines preview a defence. A filter that adds noise with standard deviation 9 counts to each reading multiplies the variance by $(9 + \tfrac16 + 81)/(9 + \tfrac16) \approx 9.8$; with 50,000 readings the difference drowns ($t = 1.1$), and ten times as many readings recover it. In this model the means stay at the true energy, so long averages remain usable for monitoring.

<Quiz id="q2" />

## PLATYPUS: energy counters against AES-NI, SGX and the kernel {#platypus}

In 2021, Lipp and colleagues showed that the RAPL counters are precise enough for full power-analysis attacks on Intel desktop, laptop and server processors (IEEE Symposium on Security and Privacy). Their attacks, called PLATYPUS, use two threat models.

- **An unprivileged attacker** is an ordinary user process. It reads the counters through the powercap files and can ask the victim to do work, for example to encrypt data with a key it does not know.
- **A privileged attacker** attacks an Intel SGX enclave, whose threat model treats the operating system as hostile. This attacker reads the registers directly from a kernel module and can also interrupt the enclave at will. With [zero-stepping](/single-stepping-enclaves-and-mcus), it can make the enclave re-execute one instruction as often as it likes, so a 50 µs counter can average the energy of a single instruction.

**What the counter distinguishes.** With enough repetitions, the authors separated different instructions by their energy, and the same instruction with operands of different Hamming weight. Loading a cache line into a register costs energy that grows with the Hamming weight of the loaded value. Accesses to mapped and unmapped kernel addresses from user space also differ in energy, and on that difference they built a break of kernel address-space layout randomisation (KASLR) that took 20 seconds and needed no timer. Two processes on different cores built a covert channel by modulating power: the sender runs energy-hungry instructions for a 1 and idles for a 0. It carried 18.7 bit/s with a bit error rate of 0.89%.

**Recovering an AES-NI key.** AES-NI computes AES in dedicated hardware in a fixed number of cycles, so it leaks nothing through timing. Its energy, however, depends on the data. The unprivileged attack targets AES-NI inside an SGX enclave and follows [correlation power analysis](/correlation-power-analysis) with one change of scale: one leakage sample is the energy of a long batch of encryptions under one key. In the easier setting, one sample covered 16,384 calls that each encrypted 16 kB. Every block in one sample carries the same input, so its data-dependent energy adds up across the whole batch, and the next sample uses a new input.

1. Collect $N$ samples, each with its input and the ciphertext that input produces.
2. For each key byte and each of the 256 guesses, predict the Hamming distance between the state before and after the last AES round.
3. Correlate the predictions with the samples; the guess with the largest correlation wins.

A correlation counts as real only if it exceeds the noise floor $4/\sqrt N$. With $N = 2{,}000{,}000$ samples, collected in 26 hours, the floor is

$$
\frac{4}{\sqrt{2{,}000{,}000}} \approx 0.0028.
$$

The last-round Hamming distance correlated at 0.0182, about 6.4 times the floor, and all 16 bytes of the last round key came out; the AES key schedule can be run backwards, so that gives the key. Each sample took about 47 ms. Under conditions closer to a real deployment, with more system noise, the same correlation fell to 0.0053. With 16,000,000 samples over 277 hours, where the floor is 0.001, the authors recovered 12 of the 16 bytes; the other 4 bytes are 32 bits, found by a search over $2^{32}$ candidates. Against a Linux kernel module using AES-NI they recovered 15 of 16 bytes from 4,000,000 samples in 50 hours, and the correct value of the last byte was the second-best guess.

**The privileged attack.** Inside SGX, the privileged attacker zero-steps the enclave's RSA code from mbed TLS and reads the core voltage from the register that updates every 150 µs. For a 1-bit the branch runs AVX instructions, which pull the voltage visibly, so each key bit can be read off. On a 512-bit test key this recovered every bit without error in 100 minutes, with one measurement per instruction.

The attacks need many hours and a victim that encrypts on demand, but no physical access. The issues were tracked as CVE-2020-8694 (the Linux driver's unprivileged access) and CVE-2020-8695 (the SGX case), and AMD tracked its driver under CVE-2020-12912.

<Quiz id="q3" />

## Collide+Power: leakage where attacker and victim data meet {#collide-power}

PLATYPUS attacks a known algorithm: the attacker predicts an intermediate value of AES. In 2023, Kogler and colleagues showed a power leak that needs no model of the victim's algorithm (USENIX Security). When attacker data and victim data occupy the same buffer or cache, the energy of moving them depends on how many bits differ between them.

Their measured model, for an attacker value $G$ and a victim value $V$ that collide in the memory hierarchy, is

$$
\begin{aligned}
P(G, V) \approx{}& a_0\,\mathrm{HD}(G, V) + w_0\,\mathrm{HW}(G)\\
&+ w_1\,\mathrm{HW}(V) + \omega.
\end{aligned}
$$

The first term is the signal: it combines the two values. The weights $w_0$ and $w_1$ and the remainder $\omega$ describe energy that each value costs on its own, plus everything else the chip does. The attacker controls $G$ and searches for the $V$ that best explains the measurements.

![Top: an attacker line holding G = 1001 0110 and a victim line holding V = 1011 0101 sit in one shared cache set, and moving both costs energy that grows with their Hamming distance, here 3. Bottom: the attacker measures with G and then with its complement 0110 1001, whose distance to V is 5, and subtracts. The difference is 2 a0 (HD − 4) = −2 a0, and the victim's Hamming weight and the slow drift cancel.](figures/collide.svg)

*Figure 2. Collide+Power. The signal is the Hamming distance between data from two security domains; measuring with a guess and its complement removes the terms that do not depend on both.*

**A single-bit view.** Take guesses with one bit set, $G = 2^i$. Then $\mathrm{HW}(G) = 1$ for every guess, so only the distance changes: $\mathrm{HD}(2^i, V)$ is $\mathrm{HW}(V) - 1$ when bit $i$ of $V$ is set and $\mathrm{HW}(V) + 1$ when it is clear, a difference of 2. A guess that lowers the energy reveals a 1-bit of the victim's value. The real attack uses correlation over many guesses, which is more robust.

**The differential measurement.** For an 8-bit value, the complement $\bar G$ satisfies $\mathrm{HD}(\bar G, V) = 8 - \mathrm{HD}(G, V)$. Measuring with $G$ and then with $\bar G$, and subtracting,

$$
\begin{aligned}
P(G) - P(\bar G) ={}& a_0\,(2\,\mathrm{HD}(G, V) - 8)\\
&+ w_0\,(2\,\mathrm{HW}(G) - 8).
\end{aligned}
$$

The victim's own Hamming weight and the remainder $\omega$ cancel, including any slow drift that is the same for two back-to-back measurements, and the distance term appears with weight $2a_0$. If every guess has four 1-bits, the second term is zero too. The authors report that this raises the signal-to-noise ratio by 8.778 times on average.

The toy program below plays both strategies with the same budget of 4,000 measurements. The victim's byte is 0xB5, the drift between pairs has standard deviation 20 and the fast noise 4, in units where one bit of Hamming distance costs 1. Both strategies use guesses with four 1-bits and recover the byte by correlation over all 256 candidates; the helper module with the correlation function is in the full program.

```python title="collide.py"
"""Collide+Power in miniature: power follows hd(G, V) for attacker data G next to victim data V (simulated)."""
import numpy as np
from powerlib import HW, cpa

rng = np.random.default_rng(2026)
V = 0xB5                        # the victim's secret byte
A0, W0, W1 = 1.0, 6.0, 6.0      # weights of hd(G, V), hw(G) and hw(V)
DRIFT, NOISE = 20.0, 4.0        # slow background drift and fast noise, same units

def measure(G, drift):
    return A0 * HW[G ^ V] + W0 * HW[G] + W1 * HW[V] + drift + rng.normal(0, NOISE, len(G))

BAL = np.array([g for g in range(256) if HW[g] == 4])      # guesses with four 1-bits
MODEL = lambda G: HW[np.arange(256)[:, None] ^ G[None, :]]  # hd(G, v) for every candidate v
pairs = 2000                                                # 4000 measurements in each experiment
drift = rng.normal(0, DRIFT, pairs)                         # drift is shared by two back-to-back measurements
G1 = rng.choice(BAL, 2 * pairs)
r = cpa(MODEL(G1), measure(G1, drift.repeat(2)), V)
print(f"plain, 4000 single measurements:  rank {r[0]}, rho {r[1]:.3f}, best wrong {r[2]:.3f}")
G = rng.choice(BAL, pairs)
diff = measure(G, drift) - measure(G ^ 0xFF, drift)         # G, then its complement
r = cpa(MODEL(G), diff, V)
print(f"differential, 2000 pairs:          rank {r[0]}, rho {r[1]:.3f}, best wrong {r[2]:.3f}")
```

```text id="collide-out" output-of="collide"
plain, 4000 single measurements:  rank 14, rho 0.044, best wrong 0.067
differential, 2000 pairs:          rank 1, rho 0.460, best wrong 0.382
```

<details><summary>Full program</summary>

```python title="powerlib.py" id="powerlib-full"
"""Shared helpers: Hamming weights, the AES S-box and a correlation attack over 256 candidates (numpy)."""
import numpy as np

HW = np.array([bin(v).count("1") for v in range(256)])


def _sbox():
    """The AES S-box from its definition: inverse in GF(2^8), then the affine map."""
    def mul(a, b):
        r = 0
        while b:
            r, a, b = (r ^ a if b & 1 else r), ((a << 1) ^ 0x11B if a & 0x80 else a << 1), b >> 1
        return r
    inv = [0] + [next(y for y in range(1, 256) if mul(x, y) == 1) for x in range(1, 256)]
    rot = lambda v, s: ((v << s) | (v >> (8 - s))) & 0xFF
    return np.array([b ^ rot(b, 1) ^ rot(b, 2) ^ rot(b, 3) ^ rot(b, 4) ^ 0x63 for b in inv])


SBOX = _sbox()
assert SBOX[0x00] == 0x63 and SBOX[0x53] == 0xED     # two entries of the FIPS 197 table


def cpa(model, obs, secret):
    """model[c] predicts obs for candidate c; returns the secret's rank, its correlation, the best wrong one."""
    m = model - model.mean(axis=1, keepdims=True)
    o = obs - obs.mean()
    den = np.sqrt((m * m).sum(axis=1) * (o * o).sum())
    r = np.divide(m @ o, den, out=np.zeros(len(m)), where=den > 0)
    rank = 1 + int((r > r[secret]).sum())
    return rank, r[secret], np.delete(r, secret).max()
```

</details>

The plain measurements lose the byte in the drift: the correct value has rank 14. The pairs recover it with a correlation ten times larger. The model predicts both values. With four 1-bits in $G$ and five in $V$, $\mathrm{HD}(G, V)$ has variance $15/7 \approx 2.14$, so

$$
\begin{aligned}
\rho_{\text{plain}} &= \sqrt{\frac{2.14}{2.14 + 20^2 + 4^2}} \approx 0.072,\\
\rho_{\text{diff}} &= \sqrt{\frac{4 \times 2.14}{4 \times 2.14 + 2 \times 4^2}} \approx 0.460.
\end{aligned}
$$

The plain run's 0.044 sits within the scatter expected at this size, below the noise floor $4/\sqrt{4000} \approx 0.063$. The best wrong candidate in the differential run, 0.382, is a byte one bit away from 0xB5, which predicts almost the same distances; correlation separates the neighbours only because the correct one fits slightly better.

**Results and limits.** The authors leak single-bit differences with fewer than 23,000 measurements. Their MDS-Power variant, which places the attacker on the sibling hardware thread of a victim that keeps using its secret, in the manner of [microarchitectural data sampling](/microarchitectural-data-sampling), leaked 4.82 bit/h with a success rate of 98.9%. Their Meltdown-Power variant pulls data at rest from kernel memory into the cache with prefetch gadgets and leaked 0.136 bit/h when the victim value was repeated across the whole cache line; with throttling as the signal and a realistic prefetch gadget, it would need more than a year per bit. The leak is tracked as CVE-2023-20583. The rates are low, but the leak does not depend on the victim's algorithm, so constant-time code leaks whenever an unchanging secret sits next to the attacker's data.

## When counters are closed, power becomes time {#power-to-time}

Making the counters privileged removes the meter, but power still changes something software can observe. A processor near its power limit lowers its clock frequency, and it reaches that limit sooner when it computes on data that costs more energy. A power difference thus becomes a frequency difference, and then a timing difference that any clock can measure, even across a network. [Hertzbleed](/system-level-timing-channels#hertzbleed) is the best-known attack built this way. Collide+Power works through throttling too, at a cost the authors measured: a throttling-based attack needs 133.3 times more samples than one that reads the energy counter directly.

<Quiz id="q4" />

## Sensors built from logic on a shared FPGA {#fpga-sensors}

FPGAs are rented in clouds, with Amazon's EC2 F1 instances the best-known example, and sit beside processor cores in system-on-chip devices such as Xilinx's Zynq family. Proposals to share one FPGA among several customers, and the provider's own "shell" logic that sits beside every customer's design, mean that circuits from different trust domains run on one die. No wire connects them, but they share the power distribution network.

**Why a neighbour's activity changes the voltage.** The network has resistance and inductance between the regulator and the transistors. A switching circuit draws current, and the local supply sags by roughly $R \cdot I + L \cdot dI/dt$; decoupling capacitors smooth the sag but cannot remove it. Lower voltage makes every logic cell slower. A circuit whose delay can be measured is therefore a voltmeter, and since the [dynamic power](/why-power-leaks#dynamic-power) of the victim follows its switching activity, the voltmeter reads the victim's power.

**The ring oscillator.** A ring oscillator is an odd number of inverting stages connected in a loop, with an AND stage so that an enable signal can start and stop it. A signal travels around the loop twice per period, so with $n$ stages of delay $t_d$ the frequency is

$$
f_{\mathrm{RO}} = \frac{1}{2\,n\,t_d}.
$$

The oscillator clocks a counter. A second counter, driven by the FPGA's reference clock at $f_{\mathrm{ref}}$, opens a window of $C_{\mathrm{ref}}$ cycles; when the window closes, the oscillation count $C_{\mathrm{RO}}$ gives $f_{\mathrm{RO}} \approx C_{\mathrm{RO}}\,f_{\mathrm{ref}}/C_{\mathrm{ref}}$, within one count of quantisation. For example, an oscillator at 900 MHz counted for 1000 cycles of a 100 MHz clock (10 µs) gives 9000 counts, and a 1% drop in frequency removes 90 of them.

![Left: a ring oscillator made of one inverter and an AND stage with an enable input, driving a counter of toggle flip-flops. A reference counter clocked at 100 megahertz closes the window. Right: the victim's logic and the sensor sit in different regions of the FPGA with no wire between them, but both hang from the same power network fed by one regulator; the victim's current makes the supply sag at the sensor.](figures/ro-sensor.svg)

*Figure 3. A ring-oscillator sensor. Logic isolation leaves the shared power network in place, and the network carries the victim's activity to the sensor as a voltage.*

**A model of the sensor.** The model below uses the alpha-power law of Sakurai and Newton: a logic stage's delay grows as $V/(V - V_{\mathrm{th}})^{\alpha}$, so the frequency grows as $(V - V_{\mathrm{th}})^{\alpha}/V$. The regulator gives 1.000 V, the shared network has 4 mΩ of resistance and a 2 µs time constant, the threshold is 0.40 V and $\alpha = 1.3$, and the oscillator runs at 900 MHz at 1 V. These values were chosen so that 3 A of extra current changes the frequency by about 1.4%, close to the change Zhao and Suh measured with a large block of switching logic on a real board. Each reading adds 2 counts of random jitter and starts at a random phase.

<details><summary>Full program</summary>

```python title="ro_model.py"
"""A ring-oscillator voltage sensor on a shared power network (a simple physical model)."""
import numpy as np

V_REG, R_PDN, TAU = 1.000, 0.004, 2e-6   # regulator volts, network ohms, network time constant (s)
VTH, ALPHA = 0.40, 1.3                   # threshold voltage and alpha-power-law exponent
F0, CLK = 900e6, 100e6                   # RO frequency at 1 V, reference clock (Hz)

def ro_freq(v):                          # stage delay grows as V / (V - Vth)^alpha
    g = lambda x: (x - VTH) ** ALPHA / x
    return F0 * g(v) / g(V_REG)

def supply(current, dt=None):            # volts at the sensor; with dt, the network lags by TAU
    target = V_REG - R_PDN * np.asarray(current, dtype=float)
    if dt is None:
        return target
    v, out = V_REG, []
    for t in target:
        v += (t - v) * (1 - np.exp(-dt / TAU))
        out.append(v)
    return np.array(out)

def ro_count(v, cycles, rng, jitter=2.0):  # oscillations counted in `cycles` reference cycles
    exact = ro_freq(v) * cycles / CLK
    return np.floor(exact + rng.random(np.shape(v)) + rng.normal(0, jitter, np.shape(v)))
```

</details>


The first program sweeps the extra current and asks what one count is worth for three window lengths.

```python title="ro_sensor.py"
"""How a ring-oscillator count responds to extra current on the shared network."""
from ro_model import CLK, R_PDN, ro_freq, supply

print("extra current  supply    RO frequency  count in 1000 cycles  change")
f_idle = ro_freq(supply(0.0))
for amps in [0.0, 0.5, 1.0, 2.0, 3.0]:
    v = supply(amps)
    f = ro_freq(v)
    print(f"{amps:9.1f} A  {v:.4f} V  {f / 1e6:8.2f} MHz  {f * 1000 / CLK:12.1f}  {100 * (f / f_idle - 1):8.2f}%")
slope = (ro_freq(1.0005) - ro_freq(0.9995)) / 1e-3 * 1000 / CLK     # counts per volt in 1000 cycles
for cycles in [100, 1000, 10000]:
    per_count = 1 / (slope * cycles / 1000)                        # volts per count
    print(f"window {cycles:5d} cycles ({cycles / CLK * 1e6:5.1f} us): one count = "
          f"{per_count * 1e3:.3f} mV = {per_count / R_PDN * 1e3:.0f} mA")
```

```text id="sensor-out" output-of="ro_sensor"
extra current  supply    RO frequency  count in 1000 cycles  change
      0.0 A  1.0000 V    900.00 MHz        9000.0      0.00%
      0.5 A  0.9980 V    897.90 MHz        8979.0     -0.23%
      1.0 A  0.9960 V    895.79 MHz        8957.9     -0.47%
      2.0 A  0.9920 V    891.56 MHz        8915.6     -0.94%
      3.0 A  0.9880 V    887.32 MHz        8873.2     -1.41%
window   100 cycles (  1.0 us): one count = 0.952 mV = 238 mA
window  1000 cycles ( 10.0 us): one count = 0.095 mV = 24 mA
window 10000 cycles (100.0 us): one count = 0.010 mV = 2 mA
```

The count falls almost linearly with the current, which is why Zhao and Suh could treat the frequency as a linear function of the local voltage. The last three lines show the sensor's basic trade-off. A longer window resolves smaller currents, because one count is worth less, but it averages over more time, so short events blur. Resolution is bought with time or with more oscillators: summing 20 oscillators, as Zhao and Suh did, multiplies the signal by 20 and the independent jitter only by $\sqrt{20}$.

![Top: a step plot of the victim's extra current, zero while idle, then eight 6-microsecond steps of 2 amperes for a 1-bit and 1 ampere for a 0-bit, for the bits 1 0 1 1 0 0 1 0. Bottom: the summed count of 20 simulated ring oscillators, one reading every 0.5 microseconds, near 9000 while idle, falling toward about 8916 during the 2-ampere steps and about 8958 during the 1-ampere steps, with a short lag after each change.](figures/ro-response.svg)

*Figure 4. The simulated sensor watching a victim whose current depends on secret bits, as in a square-and-multiply loop where a 1-bit switches both multipliers. The count follows the current with the lag of the power network.*

**What Zhao and Suh measured.** In 2018, Mark Zhao and G. Edward Suh built this sensor on a Zynq board that pairs two Arm cores with FPGA fabric (IEEE Symposium on Security and Privacy). Their oscillators had a single inverting stage, which improves resolution and reduces the dependence on temperature, and they summed 20 of them, counted against a 100 MHz reference clock. The baseline frequency averaged 914.7 MHz. With 6,400 copies of a "power virus" circuit switching in one region, oscillators inside that region slowed by about 1.3% to 1.5%, and oscillators at the far end of the chip still slowed by 0.9% to 1.1%.

They then attacked a 1024-bit RSA circuit on the same FPGA, which computes square-and-multiply in hardware and switches more logic for a 1-bit, by [simple power analysis](/simple-power-analysis#reading), the reading of key bits from one trace. Over ten keys, a sensor placed by hand recovered each key with 3.7 traces on average. Separated from the RSA circuit by a fence of unused logic, it needed 8.9 traces. With no placement constraints, placed wherever the tools chose, it needed 11.4. The same sensor also saw the power of programs on the Arm cores, which broke a timing defence that padded an RSA program on the processor to constant time.

**Time-to-digital converters.** The other common sensor is a delay line: a row of latches records how far a clock edge has travelled along a chain of buffers when the next edge arrives, and at a lower voltage it travels less far. In 2018, Schellenberg, Gnad, Moradi and Tahoori used such a sensor inside a Spartan-6 FPGA to run correlation power analysis on an AES core in the same device (DATE). With 5,000 traces the correct key stood out with a correlation of about 0.2, against about 0.3 when the same core was measured externally with an oscilloscope, and the attack still worked with the sensor at the far side of the chip. In 2020, Glamočanin, Coulon, Regazzoni and Stojilović recovered an AES key with a delay-line sensor on an Amazon EC2 F1 instance (DATE), which moved the attack from laboratory boards to a commercial cloud.

<Quiz id="q5" />

### From counts to a key {#remote-cpa}

A sensor reading is a power trace with fewer samples and more noise, so [correlation power analysis](/correlation-power-analysis#attack) applies to it unchanged. The last program puts a victim on the same simulated FPGA: an AES S-box lookup whose current grows by 30 mA for each 1-bit of $S(p \oplus k)$, on top of 1 A of other activity that fluctuates by 0.1 A. The attacker takes one 100-cycle reading per encryption, during the lookup. Fewer counts mean more current, so the program correlates the counts with the negated Hamming-weight prediction.

```python title="ro_cpa.py"
"""CPA on simulated RO counts: a victim's AES S-box lookup on the same FPGA (seed 2026)."""
import numpy as np
from powerlib import HW, SBOX, cpa
from ro_model import ro_count, supply

rng = np.random.default_rng(2026)
KEY = 0x2B                          # the victim's key byte
PER_BIT, OTHER = 0.030, 0.100       # amperes per 1-bit of S(p xor k); noise of other activity (A)
N = 10_000
p = rng.integers(0, 256, N)         # known plaintext bytes
amps = 1.0 + PER_BIT * HW[SBOX[p ^ KEY]] + rng.normal(0, OTHER, N)
counts = ro_count(supply(amps), 100, rng)            # one 100-cycle reading per encryption
model = HW[SBOX[np.arange(256)[:, None] ^ p[None, :]]]
for n in [250, 500, 1000, 2000, 5000, 10000]:
    rank, rho, wrong = cpa(-model[:, :n], counts[:n], KEY)   # more 1-bits, fewer counts
    print(f"{n:6d} readings: rank of the key {rank:3d}, rho {rho:.3f}, best wrong {wrong:.3f}")
```

```text id="cpa-out" output-of="ro_cpa"
   250 readings: rank of the key  27, rho 0.078, best wrong 0.233
   500 readings: rank of the key   1, rho 0.130, best wrong 0.110
  1000 readings: rank of the key   1, rho 0.127, best wrong 0.077
  2000 readings: rank of the key   1, rho 0.093, best wrong 0.071
  5000 readings: rank of the key   1, rho 0.102, best wrong 0.046
 10000 readings: rank of the key   1, rho 0.085, best wrong 0.037
```

The correlation settles near the value the model predicts. One count is worth 238 mA in a 100-cycle window, and the Hamming weight of a random byte has variance 2, so the signal has a standard deviation of $0.030 \times \sqrt 2 / 0.238 \approx 0.178$ counts. The noise combines 2 counts of jitter, $0.1/0.238 \approx 0.42$ counts of other activity and $\sqrt{1/6} \approx 0.41$ counts of rounding into about 2.08 counts, and the correlation is $0.178/\sqrt{0.178^2 + 2.08^2} \approx 0.085$. The key ranks first from 500 readings on in this run, earlier than [Mangard's formula](/success-rate-key-rank-and-trace-counts#formula) promises: at 99.99% confidence against one wrong guess it asks for about $28/\rho^2 \approx 3900$ readings, and a single run can be lucky.

<Quiz id="q6" />

## Defences and what they cost {#defences}

Each channel in this chapter has a signal that depends on secret data, an interface or shared resource that carries it, and an attacker who can repeat the measurement. Defences act on each part; the cheapest act on the interface.

![Four stacked layers. Interface: energy counters readable only by root, which stops unprivileged readers but misses a malicious operating system attacking SGX. Signal: filtered energy with noise and a changed update rate, while the chip's power control keeps the unfiltered value, which costs the attacker more readings. Sharing: no untrusted code on the sibling hardware thread, no energy registers in guest virtual machines, turbo and frequency scaling turned off, and on FPGAs design checks, fences or a device of one's own. Application: masking and hiding for one algorithm and renewing secrets by wall-clock time, at a cost in cycles, area and key management.](figures/defences.svg)

*Figure 5. Defences against software-visible power channels, by layer, with what each one stops.*

**Restrict the interface.** Linux changed the powercap files in November 2020 so that only the administrator can read them; tools that read them must run as root. This stops the unprivileged PLATYPUS attacks and costs only convenience. It does nothing against a hostile operating system, the attacker SGX is meant to resist, which reads the registers directly. AMD's driver was restricted in the same way and later removed from Linux.

**Filter the signal.** For that stronger attacker, Intel changed the microcode. The first update reported energy estimated from activity counters instead of the current measured at the voltage regulator whenever SGX was enabled. A later revision adds random noise to the reported energy and changes how often it is updated. A one-way bit in a model-specific register turns this filtering on until the next reset, and enabling SGX or Intel's TDX normally sets it. The chip's own power control keeps using the unfiltered value. Only software readers see the filtered one, and Intel warns their readings lose accuracy: typically under 2% standard deviation over one second, and 5-15% over 100 ms. The counter model above shows the cost to an attacker: noise with standard deviation 9 counts multiplied the readings needed by about ten, a constant factor exactly like the [noise of a hiding countermeasure](/hiding-countermeasures#noise). Lipp and colleagues point out the remaining step for SGX: a remote verifier must be able to tell from attestation that the patched microcode runs, which requires a recovery of the trusted computing base.

**Limit sharing.** Hypervisors that do not pass the energy registers to guest virtual machines close the channel between tenants, and Intel's guidance says they then need no filtering. MDS-Power needs the sibling hardware thread, so scheduling only mutually trusting code on the two threads of a core stops it. Disabling Turbo Boost and SpeedStep on Intel, or Cool'n'Quiet on AMD, makes the processor reach its power limit less often and so curbs throttling-based attacks, at the price of peak performance and idle power.

**Harden the application.** [Masking](/masking-in-software#order) and [hiding](/hiding-countermeasures#hiding-vs-masking) protect a specific algorithm and cost what earlier chapters computed. They do not stop everything here: PLATYPUS notes that zero-stepping lets an attacker average one instruction's Hamming-weight leak as often as it likes, which weakens masking inside SGX. Collide+Power works against a constant victim value, so its authors suggest changing secrets by wall-clock time; a key that is renewed every few minutes cannot be read at a few bits per hour. Renewal by use count does not help, because an unused key can still be leaked.

**FPGA defences.** A cloud provider can examine a customer's design before loading it. A ring oscillator is a combinational loop, which a netlist check can find and reject. Zhao and Suh point out that legitimate designs use loops too, for example ring-oscillator [physically unclonable functions](/physically-unclonable-functions), and delay-line sensors contain no loop at all. Later work turned the critical paths of benign-looking logic into sensors as well, so a design check raises the bar without closing the channel. Fences of unused logic between tenants weaken the signal, but Zhao and Suh's fenced sensor still recovered every key. Krautter and colleagues proposed active fences in 2019 (ICCAD): a band of ring oscillators between victim and attacker, switched on by a sensor of the defender's own, that drowns the victim's signal in noise at the cost of area and power. The strongest option is to give each tenant a whole FPGA, at the price of the utilisation that sharing promised; even then, as Zhao and Suh note, the tenant's logic shares the die with the provider's shell.

**How the defences are evaluated.** As for other power countermeasures: repeat the attack, or a [fixed-versus-random leakage test](/leakage-assessment-tvla), on the readings the attacker can actually get, and report how many readings it takes for $t$ to cross 4.5 or for the key to rank first. For an interface restriction, show that the unprivileged reader receives an error.

<Quiz id="q7" />

<Quiz id="q8" />

## A last exercise {#exercise}

A cloud provider plans to publish, every second, the energy each virtual machine used in that second, rounded to whole joules. A neighbour's AES service uses 0.01 J more per second for one class of plaintext than for another, and its readings vary by 0.5 J from second to second for unrelated reasons. If another tenant could see those readings, with a random rounding phase, how many seconds of readings per class would it need to reach $t = 4.5$? What should the provider change?

> [!SOLUTION] Show solution
>
> 1. With a random rounding phase, each reading is unbiased, and its variance is the background variance plus about $\tfrac16$ for rounding to whole joules, the average of $p(1-p)$ over a random fraction $p$ (the worst case, $p = \tfrac12$, gives $\tfrac14$):
>
>    $$
>    \sigma^2 + \tfrac16 = 0.25 + 0.167 = 0.417\ \text{J}^2.
>    $$
>
> 2. The number of readings per class for a difference $\delta = 0.01$ J is
>
>    $$
>    \begin{aligned}
>    n &= 2\left(\frac{4.5 \times \sqrt{0.417}}{0.01}\right)^2\\
>    &\approx 168{,}750,
>    \end{aligned}
>    $$
>
>    which at one reading per second is about 47 hours per class.
>
> 3. Two days of readings is within reach of a patient tenant, so rounding gives no real protection. The provider should show each tenant only its own readings, the interface restriction applied to tenants, and aggregate anything shared over many machines and long intervals.

The [next chapter](/power-and-em-analysis-interview-questions) collects interview questions on the whole of this part, from leakage models to the channels in this chapter.

## Sources {#sources}

- Lipp, Kogler, Oswald, Schwarz, Easdon, Canella and Gruss, "PLATYPUS: Software-based Power Side-Channel Attacks on x86", IEEE Symposium on Security and Privacy 2021.
- Kogler, Juffinger, Giner, Gerlach, Schwarzl, Schwarz, Gruss and Mangard, "Collide+Power: Leaking Inaccessible Data with Software-based Power Side Channels", USENIX Security Symposium 2023.
- Zhao and Suh, "FPGA-Based Remote Power Side-Channel Attacks", IEEE Symposium on Security and Privacy 2018.
- Schellenberg, Gnad, Moradi and Tahoori, "An Inside Job: Remote Power Analysis Attacks on FPGAs", DATE 2018.
- Glamočanin, Coulon, Regazzoni and Stojilović, "Are Cloud FPGAs Really Vulnerable to Power Analysis Attacks?", DATE 2020.
- Krautter, Gnad, Schellenberg, Moradi and Tahoori, "Active Fences against Voltage-based Side Channels in Multi-Tenant FPGAs", ICCAD 2019.
- Sakurai and Newton, "Alpha-Power Law MOSFET Model and its Applications to CMOS Inverter Delay and Other Formulas", IEEE Journal of Solid-State Circuits 1990.
- Intel, "Running Average Power Limit Energy Reporting" security guidance, and the Intel Software Developer's Manual (the RAPL registers).
