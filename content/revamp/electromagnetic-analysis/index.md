---
title: "Electromagnetic Analysis: Near-Field Probes, Localisation and Emanations at a Distance"
slug: "electromagnetic-analysis"
date: "2026-12-24"
updated: "2026-12-24"
description: "The currents that make a chip's power consumption also make electromagnetic fields. This chapter explains how a small probe over the right block measures a cleaner signal than the supply wire, how data rides on carriers that reach antennas metres away, and which defences reduce the signal or the information it carries."
tags: [hardware-security, side-channels, electromagnetic-analysis, em-probes, localisation, tempest, screaming-channels, cpa]
series: "hardware-security"
series_order: 115
teaches: [hws-em-analysis, hws-em-localisation, hws-far-field-emanations]
mentions: [hws-cpa, hws-cmos-dynamic-power, hws-snr, hws-trace-count-formula, hws-tvla, hws-template-attack, hws-boolean-masking]
prerequisites: [machine-learning-profiled-attacks]
merged_from: []
---

Power analysis measures one number at a time: the total current that flows through the chip's supply pin. Every switching transistor contributes to that current, the ones that handle the key and the thousands that do not. The same currents also produce electromagnetic fields, and a field can be measured without touching the supply at all. A small coil held a fraction of a millimetre above the chip picks up mostly the circuits directly beneath it, and an antenna across a room can pick up signals that leave the chip on its own clock lines, cables or radio.

Quisquater and Samyde presented electromagnetic attacks on smart cards at the EUROCRYPT 2000 rump session under the names simple and differential electromagnetic analysis (SEMA and DEMA), after their power counterparts, and showed in a 2001 paper (E-smart) that the electromagnetic attack obtains at least the same results as power analysis. In the same year Gandolfi, Mourtel and Olivier (CHES 2001) recovered the complete keys of DES, RSA and COMP128 implementations on three different chips from their emanations. In 2002 Agrawal, Archambeault, Rao and Rohatgi (CHES) showed that the emanations consist of many signals, each leaking somewhat different information and some leaking more than the power does.

This chapter builds the physics from a current loop, then uses a simulated toy chip to show why localisation raises the signal-to-noise ratio, how a probe position is found, how data modulates a carrier and how demodulation recovers it, and how leaks reach a receiver metres away. Every experiment runs on simulated traces from the chapter's own model; the published measurements are reported as their authors give them.

## From switching current to a magnetic field {#fields}

When a CMOS output switches from 0 to 1, current flows from the supply through the pull-up transistors into the load capacitance, and when it switches back the charge flows to ground. [Dynamic power](/why-power-leaks#dynamic-power) counts the energy of these pulses. Here the interest is in their path: each pulse runs around a closed loop formed by the supply grid, the switching cell and the ground grid. A current loop is a small electromagnet. Its magnetic field is proportional to the current, and it changes as fast as the current does.

A probe used in published work is usually a small coil of wire, a loop with one or a few turns. By Faraday's law, a changing magnetic flux $\Phi$ through the coil induces a voltage

$$
V = -N\,\frac{d\Phi}{dt},
$$

where $N$ is the number of turns. Two consequences follow. The probe responds to the rate of change of the current, so an electromagnetic trace looks like the derivative of a power trace, with a positive and a negative lobe around each clock edge. And the probe responds most strongly to loops whose field passes through its own area, which means loops close to it and parallel to it.

**A worked loop.** Take a loop on the die carrying 1 mA around a radius of 50 µm, and let the current rise in 1 ns. On the axis of a circular loop of radius $a$, at height $z$, the field is

$$
B(z) = \frac{\mu_0 I a^2}{2\,(a^2 + z^2)^{3/2}} .
$$

When $z$ is much larger than $a$, this is close to $\mu_0 I a^2 / (2 z^3)$: the field falls as the cube of the distance. The program evaluates it at five heights and the voltage induced in a one-turn coil of radius 0.25 mm held 0.5 mm above, treating the field as uniform over the coil (which overestimates the flux by about 40 percent at this coil size, since the field off the axis is weaker).

```python title="fields.py"
from math import pi

MU0 = 4e-7 * pi                     # permeability of free space (T m / A)
I, A = 1e-3, 50e-6                  # a current loop on the die: 1 mA around a 50 um radius
RISE = 1e-9                         # the current rises from 0 to I in 1 ns
COIL = 0.25e-3                      # probe: one turn of radius 0.25 mm


def b_axis(z):
    """Field on the axis of a circular current loop, at height z above it (tesla)."""
    return MU0 * I * A ** 2 / (2 * (A ** 2 + z ** 2) ** 1.5)


print("height    field (nT)  relative to 0.5 mm")
for mm in (0.25, 0.5, 1.0, 2.0, 4.0):
    b = b_axis(mm * 1e-3)
    print(f"{mm:4.2f} mm  {b * 1e9:9.4f}   {b / b_axis(0.5e-3):8.4f}")

b = b_axis(0.5e-3)
emf = pi * COIL ** 2 * b / RISE     # Faraday: V = turns * area * dB/dt
print(f"at 0.5 mm: dB/dt = {b / RISE:.1f} T/s, induced voltage {emf * 1e6:.1f} uV")
```

```text id="fields-out" output-of="fields"
height    field (nT)  relative to 0.5 mm
0.25 mm    94.7872     7.6564
0.50 mm    12.3802     1.0000
1.00 mm     1.5649     0.1264
2.00 mm     0.1962     0.0158
4.00 mm     0.0245     0.0020
at 0.5 mm: dB/dt = 12.4 T/s, induced voltage 2.4 uV
```

Each doubling of the height divides the field by close to 8. Going down from 0.5 mm to 0.25 mm gains a factor of 7.66 rather than 8, because 0.25 mm is only five loop radii away and the $a^2$ term still matters. Lifting the probe from 0.5 mm to 4 mm costs a factor of about 500. The induced voltage is tiny: a field of 12.4 nT that appears within a nanosecond gives at most about 2.4 µV in the coil. Published setups therefore follow the probe with a low-noise amplifier, and many chips are opened (decapsulated) in the lab so that the probe can sit within a fraction of a millimetre of the die.

The cube law is the source of localisation. Two loops that differ in distance from the probe by a factor of 2 differ in their contribution by a factor of 8 in amplitude and 64 in variance. A probe directly above one block therefore hears that block loudly and the rest of the chip faintly.

**Magnetic and electric probes.** A coil senses the magnetic field and hence current. A short exposed wire tip senses the electric field and hence voltage swings on nearby conductors. Both are used; coils dominate in published attacks because currents carry the data-dependent signal. The orientation matters too: a coil lying flat senses the vertical component of the field, and a coil standing on edge senses a horizontal one, so the same position can give different traces with the probe turned.

<Quiz id="q1" />

## Near field and far field {#near-far}

The cube law holds only close to the source. A changing current also launches a wave that carries energy away at the speed of light. Its field falls as $1/r$, which is far slower than $1/r^3$. The two parts are equal at about

$$
r_0 = \frac{\lambda}{2\pi}, \qquad \lambda = \frac{c}{f},
$$

where $\lambda$ is the wavelength at frequency $f$. Inside $r_0$ is the near field, where the stored (reactive) field dominates and falls steeply. Outside is the far field, where only the radiated wave remains.

For a signal at 100 MHz, $\lambda = 3$ m and $r_0 \approx 0.48$ m. A probe 0.5 mm above a die is about a thousand times closer than that, deep in the near field, where the $1/r^3$ fall-off gives sharp spatial selectivity. An antenna several metres away is in the far field, where moving from 2 m to 4 m only halves the amplitude (6 dB) instead of dividing it by 8 (18 dB). Far-field emanations carry less spatial information, since everything on the chip is at practically the same distance, but they carry it much farther.

A tiny loop on the die radiates very weakly, because its size is a minute fraction of a wavelength. Strong far-field signals come from larger conductors driven by the chip: clock and bus lines on the board, cables, heat sinks and, most effectively, the chip's own radio antenna. Sections [Emanations at a distance](#far-field) and [Carriers and demodulation](#carriers) return to them.

## Why a probe over the right block beats the supply wire {#localisation}

The supply current is the sum of everything the chip does. When an attacker targets one AES S-box output, the activity of the CPU, the memories and the buses adds variance that is unrelated to the key. This **algorithmic noise** lowers the [signal-to-noise ratio](/side-channel-fundamentals#snr), and the correlation CPA can reach falls with it, as $\rho = 1/\sqrt{1 + 1/\mathrm{SNR}}$ ([derived in the CPA chapter](/correlation-power-analysis#theory)). A probe weights each source by its coupling instead of adding them all with weight 1, so it can leave most of the algorithmic noise out.

**The toy chip.** The model is a 4 mm by 4 mm die with four blocks (Figure 1). The AES block switches the 8 bits of $v = S(p \oplus k)$, so its activity is $\mathrm{HW}(v)$. A CPU, a RAM and a DMA engine each switch a random 32-bit word in the same clock cycle. Each instrument adds Gaussian noise with $\sigma = 1$, measured in units of one switching bit. The supply current sees every block with weight 1. The probe, at height $h = 0.5$ mm, sees a block whose centre is at distance $r$ from the probe tip with coupling $(h/r)^3$, which is 1 straight above it. The model treats each block as a point source and ignores the probe's orientation; it keeps only the cube law.

![A 4 mm by 4 mm die with four 1 mm blocks. AES, switching 8 bits, sits at x 2.75 mm, y 1.25 mm. A CPU, a RAM and a DMA engine each switch 32 bits. Probe position A is straight above the AES block, B is 0.5 mm from A on the block's edge, and C is above the CPU.](figures/die-map.svg)

*Figure 1. The toy chip. The supply current adds all four blocks; a probe at A, B or C weights them by distance.*

**The SNR at each place.** A uniformly random byte has 8 independent bits of variance $\tfrac14$ each, so $\mathrm{Var}(\mathrm{HW}(v)) = 2$, and a random 32-bit word contributes 8. For a probe with coupling $c_b$ to block $b$,

$$
\mathrm{SNR} = \frac{2\,c_{\text{AES}}^2}{8\,(c_{\text{CPU}}^2 + c_{\text{RAM}}^2 + c_{\text{DMA}}^2) + \sigma^2} .
$$

- **Supply current**: every $c_b = 1$, so $\mathrm{SNR} = 2/(24 + 1) = 0.08$ and $\rho = 1/\sqrt{13.5} \approx 0.272$. The other blocks contribute 24 of the 25 units of noise.
- **Probe at A**: $c_{\text{AES}} = 1$, and the nearest other block is about 2.1 mm away, so its coupling is only about 0.0131. The other blocks add almost nothing, and $\mathrm{SNR} \approx 1.99$, $\rho \approx 0.816$.
- **Probe at B**, 0.5 mm off the centre: $r = \sqrt{0.5^2 + 0.5^2} \approx 0.707$ mm, so $c_{\text{AES}} = (0.5/0.707)^3 \approx 0.354$. The signal variance drops to $2 \times 0.125 = 0.25$ and $\mathrm{SNR} \approx 0.248$.
- **Probe at C**, over the CPU: the AES coupling is about 0.0121, and the CPU's 8 units of variance arrive in full, so the SNR is about $3 \times 10^{-5}$.

The model's core is the coupling and the weights:

```python title="emsim.py" id="emsim-core"
H = 0.5                                    # probe height above the currents (mm)
SIGMA = 1.0                                # instrument noise, the same for probe and shunt
# block: (x mm, y mm, bits switched); AES switches HW(S(p ^ k)), the others random words
BLOCKS = {"AES": (2.75, 1.25, 8), "CPU": (1.25, 2.75, 32),
          "RAM": (0.75, 0.75, 32), "DMA": (3.25, 3.25, 32)}


def coupling(px, py, bx, by):
    """Probe at (px, py) over a block at (bx, by): (h / r)^3, which is 1 straight above."""
    return (H / np.sqrt(H * H + (px - bx) ** 2 + (py - by) ** 2)) ** 3


def weights(probe, gain=1.0):
    """Weight of every block: a probe position (x, y), or None for the supply current."""
    if probe is None:
        return {b: 1.0 for b in BLOCKS}
    return {b: gain * coupling(*probe, x, y) for b, (x, y, _) in BLOCKS.items()}
```

<details><summary>Full program</summary>

```python title="emsim.py" id="emsim-full"
"""A toy chip for EM analysis: four blocks on a 4 mm die, a probe that couples to each block as (h / r)^3, a supply
current that sees every block with weight 1, and CPA in matrix form (numpy)."""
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

H = 0.5                                    # probe height above the currents (mm)
SIGMA = 1.0                                # instrument noise, the same for probe and shunt
# block: (x mm, y mm, bits switched); AES switches HW(S(p ^ k)), the others random words
BLOCKS = {"AES": (2.75, 1.25, 8), "CPU": (1.25, 2.75, 32),
          "RAM": (0.75, 0.75, 32), "DMA": (3.25, 3.25, 32)}


def coupling(px, py, bx, by):
    """Probe at (px, py) over a block at (bx, by): (h / r)^3, which is 1 straight above."""
    return (H / np.sqrt(H * H + (px - bx) ** 2 + (py - by) ** 2)) ** 3


def weights(probe, gain=1.0):
    """Weight of every block: a probe position (x, y), or None for the supply current."""
    if probe is None:
        return {b: 1.0 for b in BLOCKS}
    return {b: gain * coupling(*probe, x, y) for b, (x, y, _) in BLOCKS.items()}


def snr(probe, extra=(), gain=1.0):
    """AES signal variance over everything else; each switching bit has variance 1/4.
    extra: noise generators (x, y, bits); gain: field attenuation by a shield (probe only)."""
    w = weights(probe, gain)
    sig = w["AES"] ** 2 * 8 / 4
    noise = sum(w[b] ** 2 * BLOCKS[b][2] / 4 for b in BLOCKS if b != "AES")
    for x, y, bits in extra:
        c = 1.0 if probe is None else gain * coupling(*probe, x, y)
        noise += c * c * bits / 4
    return sig / (noise + SIGMA ** 2)


def simulate(n, key, rng):
    """n encryptions: plaintext bytes and the switching activity of every block."""
    pts = rng.integers(0, 256, n)
    act = {"AES": HW[SBOX[pts ^ key]].astype(float)}
    for b in ("CPU", "RAM", "DMA"):
        act[b] = rng.binomial(BLOCKS[b][2], 0.5, n).astype(float)   # HW of a random word
    return pts, act


def measure(act, probe, rng):
    """One sample per trace as the probe (or the shunt, probe=None) sees it, plus instrument noise."""
    w = weights(probe)
    return sum(w[b] * act[b] for b in BLOCKS) + rng.normal(0.0, SIGMA, len(act["AES"]))


def cpa(pts, t):
    """Correlation of the samples with HW(S(p ^ g)) for all 256 guesses g."""
    hyp = HW[SBOX[pts[:, None] ^ np.arange(256)[None, :]]].astype(float)
    hc, tc = hyp - hyp.mean(axis=0), t - t.mean()
    return (hc.T @ tc) / np.sqrt((hc ** 2).sum(axis=0) * (tc ** 2).sum())
```

</details>

**The attack at four places.** The next program simulates 1000 encryptions with the FIPS 197 example key byte $k = \mathtt{0x2b}$, measures the same encryptions with the supply current and with the probe at A, B and C, and runs CPA on each. It reports the model SNR, the predicted $\rho$, the measured $|r|$ of the true key, its rank among the 256 guesses, and the smallest number of traces (in steps of 10) from which the true key stays in first place.

```python title="locations.py"
import numpy as np
from emsim import simulate, measure, cpa, snr

rng = np.random.default_rng(2026)          # fixed seed: the same traces on every run
KEY, N = 0x2B, 1000
pts, act = simulate(N, KEY, rng)           # one set of encryptions, seen from four places
places = {"supply current": None, "probe over AES": (2.75, 1.25),
          "probe 0.5 mm off": (2.75, 1.75), "probe over CPU": (1.25, 2.75)}

res = {}                                   # |r| for every guess, per place
print("place                 SNR    rho    |r|  rank  stable from")
for name, probe in places.items():
    t = measure(act, probe, rng)
    r = res[name] = np.abs(cpa(pts, t))
    rank = int((r > r[KEY]).sum()) + 1
    stable = "-"                           # smallest n (step 10) from which the key stays first
    if rank == 1:
        stable = N
        while stable > 10 and np.abs(cpa(pts[:stable - 10], t[:stable - 10])).argmax() == KEY:
            stable -= 10
    rho = 1 / np.sqrt(1 + 1 / snr(probe))  # CPA's limit for an exact HW leak
    print(f"{name:17s} {snr(probe):8.3g} {rho:6.3f} {r[KEY]:6.3f} {rank:5d}  {stable:>6}")
```

```text id="locations-out" output-of="locations"
place                 SNR    rho    |r|  rank  stable from
supply current        0.08  0.272  0.279     1     190
probe over AES        1.99  0.816  0.832     1      20
probe 0.5 mm off     0.248  0.445  0.470     1      30
probe over CPU    3.24e-05  0.006  0.021   120       -
```

![Four panels, each plotting the absolute correlation of all 256 key guesses after 1000 simulated encryptions. Supply current: the true key stands at about 0.28, above a grey band of wrong guesses. Probe over AES: the true key reaches about 0.83. Probe 0.5 mm off: about 0.47. Probe over the CPU: the true key sits inside the band of wrong guesses.](figures/cpa-locations.svg)

*Figure 2. The same encryptions, measured four ways. Only the position of the sensor changes.*

The measured correlations sit close to the predictions. With the probe over the AES block the true key is in first place from 20 traces on, against 190 for the supply current, in this one simulated run. Moving the probe 0.5 mm off the centre loses most of the advantage, and a probe over the CPU sees nothing: rank 120 is what a random guess would give.

The precise statement is this. A sensor's SNR for a target is the target's coupled signal variance divided by the sum of the coupled variances of every other source plus the instrument noise. The supply current couples to everything equally, so its SNR is limited by the chip's total activity even with a perfect instrument. A near-field probe trades a weaker absolute signal for a much smaller share of algorithmic noise. Localisation helps exactly when algorithmic noise dominates, which is the usual case for a crypto block inside a busy system-on-chip. It cannot separate sources that sit closer together than about the probe height, so a probe over a parallel AES still hears all 16 S-boxes at once.

> [!NOTE]
> Choosing $\sigma = 1$ for both instruments is generous to the probe, whose amplifier adds noise to a microvolt signal. With $\sigma = 3$ for the probe alone, its SNR at A becomes $2/(9 + 0.0039) \approx 0.222$, still almost three times the supply current's 0.08.

**Location as a leak of its own.** Localisation does more than raise the SNR. In 2012 Heyszl, Mangard, Heinz, Stumpf and Sigl (CT-RSA) showed with high-resolution probes that the field over small regions of an FPGA depends on which registers are in use. An elliptic-curve scalar multiplication that runs the same operations for every key bit, which defeats [simple power analysis](/simple-power-analysis#regular) in time, may still write to different registers depending on the bit. A probe over one register sees that difference, and the authors exploited this location-dependent leak with a template attack. A regular sequence of operations therefore protects against SPA only if the data also lands in the same places.

<Quiz id="q2" />

<Quiz id="q3" />

## Finding the hot spot {#snr-map}

The probe has to be put somewhere. In an evaluation the key is known, so the evaluator steps the probe over a grid and computes at each point a statistic of the data dependence: the SNR of a known intermediate, a correlation with a known model, or a model-free [fixed-versus-random t-test](/leakage-assessment-tvla#fixed-random). The result is an EM map of the die. An attacker without the key uses a model-free statistic, or a profiling device when one is available.

For the toy chip the program computes the model SNR at 64 positions 0.5 mm apart.

<details><summary>Full program</summary>

```python title="snr_map.py"
import numpy as np
from emsim import snr

grid = np.arange(0.25, 4.0, 0.5)           # 8 x 8 probe positions, 0.5 mm apart
S = np.array([[snr((x, y)) for x in grid] for y in grid])
shunt = snr(None)

print("SNR at each probe position, rows y = 0.25 ... 3.75 mm, columns x = 0.25 ... 3.75 mm")
for row in S:
    print(" ".join(f"{v:5.3f}" for v in row))
iy, ix = np.unravel_index(S.argmax(), S.shape)
print(f"best position: x = {grid[ix]} mm, y = {grid[iy]} mm, SNR = {S.max():.3f}")
print(f"supply current: SNR = {shunt:.3f}")
print(f"positions that beat the supply current: {(S > shunt).sum()} of {S.size}")
```

```text id="snr-map-out" output-of="snr_map"
SNR at each probe position, rows y = 0.25 ... 3.75 mm, columns x = 0.25 ... 3.75 mm
0.000 0.000 0.001 0.003 0.009 0.016 0.009 0.003
0.000 0.000 0.001 0.009 0.073 0.249 0.074 0.009
0.000 0.000 0.002 0.015 0.248 1.992 0.249 0.016
0.000 0.000 0.001 0.009 0.073 0.248 0.073 0.009
0.000 0.000 0.000 0.002 0.009 0.015 0.009 0.003
0.000 0.000 0.000 0.000 0.001 0.002 0.001 0.001
0.000 0.000 0.000 0.000 0.000 0.000 0.000 0.000
0.000 0.000 0.000 0.000 0.000 0.000 0.000 0.000
best position: x = 2.75 mm, y = 1.25 mm, SNR = 1.992
supply current: SNR = 0.080
positions that beat the supply current: 5 of 64
```

</details>

![An 8 by 8 grid of probe positions over the die, coloured by SNR on a logarithmic scale from 0.0001 to 1. The cell above the AES block reads 1.99 and its four direct neighbours read 0.25; these five cells are outlined because they beat the supply current's 0.08. The cells over the CPU, RAM and DMA blocks are nearly white.](figures/snr-map.svg)

*Figure 3. The model SNR over the die. The leak is visible only near the AES block.*

The map has a sharp peak. The best position gives an SNR of 1.99, but only 5 of the 64 positions beat the supply current: the one above the block and its four direct neighbours. A diagonal neighbour, 0.71 mm from the centre, already falls to 0.073. Localisation is therefore both an advantage and a search problem. A coarse grid can step over the hot spot entirely, and the grid spacing has to be comparable to the probe height. Published evaluations scan with motorised stages, repeat the scan at more than one probe orientation, and then refine around the best points.

For an evaluator the map is also a warning about coverage. A leakage test that passes at one position says nothing about the positions that were not measured, so a claim that a chip resists EM analysis is only as strong as the scan behind it.

<Quiz id="q4" />

## Power-analysis statistics on EM traces {#statistics}

Once an EM trace is recorded, it is a vector of samples like a power trace, and every tool of the previous chapters applies unchanged. SEMA reads operations from a single trace as [SPA](/simple-power-analysis#one-trace) does. DEMA splits traces by a predicted bit as [difference of means](/differential-power-analysis#selection) does, and correlation electromagnetic analysis is [CPA](/correlation-power-analysis#attack) on EM samples. [Templates](/template-and-profiled-attacks#phases) and [machine-learning classifiers](/machine-learning-profiled-attacks#classification) are trained on EM traces in the same way, and [TVLA](/leakage-assessment-tvla#procedure) tests them for leakage. The [ASCAD traces](/machine-learning-profiled-attacks#evaluation) of the previous chapter are EM measurements of a masked AES.

Three practical differences matter.

1. **Polarity.** A coil measures $dI/dt$, and its output flips sign when the coil is turned over. The correlation of the correct guess can be negative at one sample and positive at the next, so attacks rank guesses by $|r|$.
2. **Bandwidth.** Direct emanations are short pulses at every clock edge, so they need a wide receiver bandwidth and a fast sampler, the same [sampling and bandwidth rules](/power-measurement-setups#sampling) as power measurements.
3. **Many channels.** Each probe position, orientation and carrier frequency is a separate channel with its own SNR. Agrawal and co-authors found that different channels leak somewhat different information, and that combining them is stronger than any single one.

Agrawal and co-authors also reported instructions that leak far more in some EM channel than in the power signal. On one smart card, a bit-test instruction revealed the tested bit from a single EM sample. With the card's noise generators switched on, 20 to 30 samples still classified the bit correctly, while the power signal showed nothing after thousands of samples. A design that passes power analysis can therefore still fail EM analysis, and power-only evaluations are not enough.

> [!DEEPER] Going deeper
> How much do two channels give together? Suppose channel 1 sees $a_1 x + n_1$ and channel 2 sees $a_2 x + n_2$, with independent noise of variances $\sigma_1^2$ and $\sigma_2^2$. The weighted sum $w_1 y_1 + w_2 y_2$ with $w_i = a_i/\sigma_i^2$ (a matched filter) has signal $(a_1^2/\sigma_1^2 + a_2^2/\sigma_2^2)\,x$ and noise variance $a_1^2/\sigma_1^2 + a_2^2/\sigma_2^2$, so its SNR is
>
> $$
> \mathrm{SNR}_{1+2} = \mathrm{SNR}_1 + \mathrm{SNR}_2 ,
> $$
>
> and no other linear combination does better. Two carriers with SNR 0.3 and 0.2 combine to 0.5, which raises the correct-key correlation from $1/\sqrt{1 + 1/0.3} \approx 0.480$ to $1/\sqrt 3 \approx 0.577$. The rule fails when the noises are correlated, as they are when two probes sit close together and hear the same neighbouring block; then the combination gains less.

## Carriers and demodulation {#carriers}

Direct emanations are only part of the picture. Agrawal and co-authors observed that a chip also contains **carriers**: signals that repeat with the clock, such as the clock itself and its harmonics. Data-dependent activity changes the amplitude of these carriers (amplitude modulation, AM) or shifts their timing slightly (angle modulation, FM). A receiver tuned to one carrier and followed by a demodulator recovers a baseband trace that follows the data. The authors found that strong carriers usually lie at odd harmonics of the clock, as for a square wave, whose Fourier series has only odd terms.

On a smart card running DES with a 3.68 MHz clock, they demodulated carriers near 188, 224.5 and 262 MHz, measured with a near-field probe, and plotted the difference between the average of runs where a chosen bit was 1 and the average where it was 0, over 2000 DES runs for each plot. Each carrier showed the leak at slightly different points in time. Dividing by the clock frequency places these carriers at about the 51st, 61st and 71st harmonics, all odd.

**Why demodulate.** The receiver is not locked to the phase of the chip's carrier, so the carrier's phase relative to the trigger differs from trace to trace. A raw radio-frequency sample is then $x = e \cos(2\pi f_c t + \varphi) + n$, where the envelope $e$ carries the data and $\varphi$ is random. Averaged over $\varphi$, the cosine is zero, so the raw sample has the same mean for every data value and CPA on it finds nothing. Demodulation removes the phase. Multiply by a cosine and a sine at $f_c$ and low-pass filter:

$$
\begin{aligned}
I &= \mathrm{LP}\{x \cos 2\pi f_c t\} = \tfrac{e}{2}\cos\varphi,\\
Q &= \mathrm{LP}\{x \sin 2\pi f_c t\} = -\tfrac{e}{2}\sin\varphi,\\
2\sqrt{I^2 + Q^2} &= e .
\end{aligned}
$$

The low-pass filter removes the terms at $2 f_c$, and the magnitude no longer depends on $\varphi$.

**A simulated carrier.** The program below models a carrier at 0.1 cycles per sample (100 MHz sampled at 1 GS/s) whose amplitude rises by 0.1 for each 1 bit of $v$ while the S-box output is handled, between samples 80 and 120. The phase is random for each trace and Gaussian noise with $\sigma = 0.5$ is added. CPA runs on the raw samples and on the demodulated envelope.

```python title="demod.py"
import numpy as np
from emsim import SBOX, HW, cpa

rng = np.random.default_rng(2026)          # fixed seed: the same traces on every run
KEY, N, FC = 0x2B, 500, 0.1                # carrier: 0.1 cycles per sample (100 MHz at 1 GS/s)
t = np.arange(200)                         # 200 samples, 1 ns apart
pts = rng.integers(0, 256, N)
env = np.ones((N, t.size))                 # carrier amplitude 1, plus 0.1 per bit while v is handled
env[:, 80:120] += 0.1 * HW[SBOX[pts ^ KEY]][:, None]
phase = rng.uniform(0, 2 * np.pi, (N, 1))  # the receiver is not locked to the carrier's phase
rf = env * np.cos(2 * np.pi * FC * t + phase) + rng.normal(0, 0.5, (N, t.size))

box = np.ones(10) / 10                     # low-pass: average over one carrier period
lp = lambda x: np.array([np.convolve(row, box, "same") for row in x])
i = lp(rf * np.cos(2 * np.pi * FC * t))    # in-phase and quadrature mixing
q = lp(rf * np.sin(2 * np.pi * FC * t))
am = 2 * np.sqrt(i ** 2 + q ** 2)          # the recovered envelope

for name, x in (("raw RF", rf), ("demodulated", am)):
    r = np.abs(np.array([cpa(pts, x[:, j]) for j in range(t.size)]))   # 200 x 256
    peak = r.max(axis=0)
    rank = int((peak > peak[KEY]).sum()) + 1
    print(f"{name:11s}: key peak |r| = {peak[KEY]:.3f} at sample {r[:, KEY].argmax():3d}, "
          f"best wrong {np.delete(peak, KEY).max():.3f}, key rank {rank}")
```

```text id="demod-out" output-of="demod"
raw RF     : key peak |r| = 0.089 at sample 175, best wrong 0.190, key rank 199
demodulated: key peak |r| = 0.574 at sample 115, best wrong 0.229, key rank 1
```

On the raw samples the true key has rank 199, no better than chance, and its best correlation falls at sample 175, outside the leaking window. After demodulation it ranks first with $|r| = 0.574$, well above the best wrong guess at 0.229, at a sample inside the window. Figure 4 shows why: the average of the raw traces is flat, while the demodulated envelopes separate by data.

![Three panels over 200 samples. Top: one simulated trace, a noisy carrier. Middle: the mean of all 500 raw traces, flat near zero, because the carrier phases differ. Bottom: the mean demodulated envelope for traces whose S-box output has at most 2 one bits (grey) and at least 6 one bits (red); the red curve rises clearly higher between samples 80 and 120.](figures/modulation.svg)

*Figure 4. A modulated carrier. Averaging the raw traces cancels the carrier; demodulating first keeps the data.*

Angle modulation turned a countermeasure against itself in Agrawal's study. One card randomised its clock to blur power traces in time, and FM demodulation of its clock signal revealed a coupling between the clock and the processed data, so the randomisation became a leak of its own. Carriers are a property of the whole design, so a countermeasure has to be evaluated on every channel it might feed.

<Quiz id="q5" />

## Emanations at a distance {#far-field}

Far-field emanations are older than electromagnetic analysis of cryptography. Governments studied compromising emanations under the name TEMPEST for decades, and in 1985 van Eck (Computers & Security) showed in the open literature that the picture of a video display could be reconstructed from its radiation with modified television equipment. The same physics applies to chips: a data-dependent current that drives a long conductor radiates.

**An SSL accelerator across a room.** Agrawal and co-authors measured a server's SSL accelerator card performing 2048-bit RSA. Carriers at multiples of the 33 MHz PCI bus clock carried the leak, and they detected it up to 40 feet (about 12 m) away. Their published plot was taken at 15 feet with a log-periodic antenna, a wide-band directional antenna, tuned to 299 MHz with a 1 MHz bandwidth. At 299 MHz the near field ends at $\lambda/2\pi \approx 0.16$ m, so 15 feet is far field. The three RSA runs in the capture are visible directly, and the authors note that higher-resolution captures carry enough detail for template attacks.

**Screaming channels.** Many current chips put a radio transceiver for Bluetooth or WiFi on the same die as a processor and crypto engines. In 2018 Camurati, Poeplau, Muench, Hayes and Francillon (ACM CCS) showed that such a chip can broadcast its own side channel. Digital switching noise reaches the analogue radio through the shared silicon substrate. Transistors in the radio respond nonlinearly, and a squared sum of two tones contains their product:

$$
\begin{aligned}
(a\cos x + b\cos y)^2 &= \tfrac{a^2 + b^2}{2}\\
&\quad + \tfrac{a^2}{2}\cos 2x + \tfrac{b^2}{2}\cos 2y\\
&\quad + ab\cos(x - y)\\
&\quad + ab\cos(x + y) .
\end{aligned}
$$

The last two terms are copies of one signal shifted in frequency by the other: the transistor acts as a mixer. The data-dependent noise first modulates the clock harmonics and then the radio carrier, so copies of the leak appear at

$$
f = p\,f_{\text{carrier}} \pm q\,f_{\text{clock}} \pm r\,f_{\text{leak}}
$$

for small positive integers $p$, $q$, $r$, where $f_{\text{leak}}$ stands for the frequencies in the data-dependent signal itself, which change much more slowly than the clock. Figure 5 shows the copies at $p = 1$, ignoring the narrow spread that $f_{\text{leak}}$ adds around each one. They are amplified by the transmitter's power amplifier and sent out through the antenna (Figure 5).

![A frequency axis from 2.24 to 2.56 GHz. The Bluetooth carrier at 2.4 GHz is a tall blue bar. Short red bars mark copies at 2.272, 2.336, 2.464 and 2.528 GHz, which are 2.4 GHz minus and plus one and two times the 64 MHz clock. A pointer marks the receiver tuned to 2.528 GHz. Bar heights are illustrative.](figures/screaming.svg)

*Figure 5. Where a screaming-channel leak appears: beside the radio carrier, offset by multiples of the processor clock.*

On a Nordic nRF52832, whose processor runs at 64 MHz, the authors tuned a software-defined radio to the Bluetooth channel frequency plus twice the clock, $2.4\ \text{GHz} + 2 \times 64\ \text{MHz} = 2.528$ GHz, and saw individual AES runs and the ten rounds of the tinyAES software implementation, amplitude-modulated onto the carrier. They recovered the full AES-128 key with template attacks at 10 m in an anechoic room, using 1428 attack traces and 130,000 template traces, where each trace averaged 500 encryptions of the same input. At 3 m in a laboratory the attack needed 718 traces, and at 1 m in a noisy office 52,589. With a correlation attack they also recovered an mbedTLS AES key at 1 m with fewer than 40,000 traces.

The lesson for threat models is the one the authors drew: devices without tamper resistance, such as wearables and wireless chips, had treated EM analysis as a local physical attack out of scope. A radio that broadcasts the leak removes the need to be close. A meter that software can read removes the need for physical access altogether, as the chapter on [software-visible power channels](/software-visible-power-channels#energy-counters) shows.

<Quiz id="q6" />

## Defences and what they cost {#defences}

Agrawal and co-authors sorted defences into two classes. **Signal-strength reduction** lowers what leaves the chip: circuit redesign, shielding and physically secured zones. **Signal-information reduction** lowers what the signal says about the key: noise, randomisation, masking and frequent key changes. The toy chip puts numbers on one defence from each class: a noise generator (information reduction) and a shield (strength reduction). The program below evaluates three defences with the model SNR and turns each SNR into a trace count with [Mangard's formula](/success-rate-key-rank-and-trace-counts#formula) at 99.99% confidence, for an attacker on the supply current and an attacker with the probe at A.

<details><summary>Full program</summary>

```python title="defences.py"
from math import log, sqrt
from statistics import NormalDist
from emsim import snr

AES, CORNER = (2.75, 1.25), (0.25, 3.75)
Z = NormalDist().inv_cdf(0.9999)           # one-sided quantile for 99.99 %


def traces(s):
    """Mangard's estimate of the traces CPA needs, for an exact HW leak at this SNR."""
    rho = 1 / sqrt(1 + 1 / s)
    return 3 + 8 * Z ** 2 / log((1 + rho) / (1 - rho)) ** 2


cases = {                                  # (noise generators (x, y, bits), shield gain)
    "no defence": ([], 1.0),
    "64-bit noise source in a corner": ([(*CORNER, 64)], 1.0),
    "64-bit noise source at the AES": ([(*AES, 64)], 1.0),
    "shield, 20 dB": ([], 10 ** (-20 / 20)),
}
print("defence                           shunt SNR  traces   probe SNR  traces")
for name, (extra, gain) in cases.items():
    s1, s2 = snr(None, extra), snr(AES, extra, gain)
    print(f"{name:32s} {s1:9.4f} {traces(s1):7.0f}  {s2:9.4f} {traces(s2):7.0f}")
```

```text id="defences-out" output-of="defences"
defence                           shunt SNR  traces   probe SNR  traces
no defence                          0.0800     358     1.9922      24
64-bit noise source in a corner     0.0488     579     1.9920      24
64-bit noise source at the AES      0.0488     579     0.1176     247
shield, 20 dB                       0.0800     358     0.0200    1395
```

</details>

| Defence | Supply SNR | Traces | Probe SNR | Traces |
|---|---|---|---|---|
| none | 0.0800 | 358 | 1.9922 | 24 |
| noise source in a corner | 0.0488 | 579 | 1.9920 | 24 |
| noise source at the AES | 0.0488 | 579 | 0.1176 | 247 |
| shield, 20 dB | 0.0800 | 358 | 0.0200 | 1395 |

**Noise generators must sit with the secret.** A noise source switching 64 random bits adds 16 units of variance to the supply current wherever it is placed, so the supply attacker's count rises from 358 to 579 traces in both rows. For the probe, a source in the far corner is about 3.5 mm away and invisible, and the count stays at 24. Placed at the AES block, the same source raises the probe's count about tenfold, to 247. Countermeasures designed against power analysis assume a sensor that adds everything up, and a localised sensor breaks that assumption. The cost is the power and area of the noise source.

**Shielding.** A metal can over the package, or a dense mesh in the top metal layers, attenuates the field reaching an external probe. A 20 dB shield multiplies the field amplitude by $10^{-20/20} = 0.1$ and the signal variance by 0.01. When the instrument noise dominates, as at A, the probe's SNR falls a hundredfold to 0.02 and its count rises to 1395, worse than the supply attacker's 358. The shield does nothing for the supply current, and an attacker who removes the package removes a can along with it. The costs are packaging, heat and, for on-die meshes, routing resources. For screaming channels a shield cannot cover the antenna, whose purpose is to radiate, so the coupling has to be cut inside the chip: guard rings, substrate isolation, separate dies in one package, or never transmitting during a sensitive computation.

**Layout.** Small current loops radiate weakly: decoupling capacitors placed right next to the crypto block let its current pulses close locally instead of travelling across the chip. In 2019 Das, Nath, Chatterjee, Ghosh and Sen (IEEE HOST) traced the measurable EM leakage of a CMOS chip to its top metal layers and proposed STELLAR: route the crypto core only in the lower metal layers and connect it to the supply through a signature-attenuation circuit, so the top layers carry a current whose data dependence is strongly attenuated. In their simulated design of a 40 MHz AES-128 core, correlation EM analysis disclosed the unprotected key within 6000 traces and did not disclose the protected key with 1 million, for 1.23 times the area and 1.5 times the power of the unprotected core.

**Masking and hiding.** These work at the level of the computation and so protect every channel at once. [Masking](/masking-in-software#shares) splits each secret value into random shares, so that no single location and moment depends on the key. Localisation affects it in one specific way: if two shares are processed in different blocks, two probes can measure them separately with high SNR each and combine the samples in a [second-order attack](/masking-in-software#second-order), so the noise that masking relies on is lower than in a power measurement. [Hiding](/hiding-countermeasures) by [shuffling in time](/hiding-countermeasures#shuffling) does not move the computation in space, so it does nothing against a location leak like the one Heyszl and co-authors exploited. Frequent key changes limit the traces an attacker can collect with any sensor.

**Evaluation.** A defended design is checked with the same tools as the attack: an EM scan of the whole die at several heights and orientations with a leakage test at every point, CPA at the best points, and trace counts compared with the unprotected design. Because the scan tests many positions and samples, a few spurious failures are expected, and the threshold has to account for the number of tests.

<Quiz id="q7" />

<Quiz id="q8" />

## A last exercise {#exercise}

A chip's supply current contains the AES byte (signal variance 2) and 40 other bits that switch at random in the same cycle; the instrument noise has $\sigma = 2$. A probe over the AES block couples to the AES with weight 1, to the other 40 bits with weight 0.1, and adds its own noise of $\sigma = 2$. Compute both SNRs and the correlations CPA approaches, and estimate how many times fewer traces the probe needs by the [$1/\rho^2$ rule](/correlation-power-analysis#noise-floor).

> [!SOLUTION] Show solution
>
> 1. Each random bit has variance $\tfrac14$, so 40 bits contribute 10. For the supply current:
>
>    $$
>    \begin{aligned}
>    \mathrm{SNR}_s &= \frac{2}{10 + 4} \approx 0.143,\\
>    \rho_s &= \frac{1}{\sqrt{1 + 7}} \approx 0.354 .
>    \end{aligned}
>    $$
>
> 2. For the probe the other bits arrive with weight 0.1, so their variance is multiplied by 0.01:
>
>    $$
>    \begin{aligned}
>    \mathrm{SNR}_p &= \frac{2}{0.1 + 4} \approx 0.488,\\
>    \rho_p &= \frac{1}{\sqrt{1 + 2.05}} \approx 0.573 .
>    \end{aligned}
>    $$
>
> 3. Traces grow as $1/\rho^2 = 1 + 1/\mathrm{SNR}$, so the ratio is
>
>    $$
>    \frac{1 + 7}{1 + 2.05} \approx 2.62 .
>    $$
>
>    The probe needs about 2.6 times fewer traces. The gain is smaller than in the toy chip because here the instrument noise, which localisation cannot remove, is most of the probe's noise.

## Sources {#sources}

- Quisquater and Samyde, "ElectroMagnetic Analysis (EMA): Measures and Counter-measures for Smart Cards", E-smart 2001.
- Gandolfi, Mourtel and Olivier, "Electromagnetic Analysis: Concrete Results", CHES 2001.
- Agrawal, Archambeault, Rao and Rohatgi, "The EM Side-Channel(s)", CHES 2002.
- Heyszl, Mangard, Heinz, Stumpf and Sigl, "Localized Electromagnetic Analysis of Cryptographic Implementations", CT-RSA 2012.
- Camurati, Poeplau, Muench, Hayes and Francillon, "Screaming Channels: When Electromagnetic Side Channels Meet Radio Transceivers", ACM CCS 2018.
- Das, Nath, Chatterjee, Ghosh and Sen, "STELLAR: A Generic EM Side-Channel Attack Protection through Ground-Up Root-cause Analysis", IEEE HOST 2019.
- van Eck, "Electromagnetic Radiation from Video Display Units: An Eavesdropping Risk?", Computers & Security, 1985.
- Mangard, Oswald and Popp, *Power Analysis Attacks: Revealing the Secrets of Smart Cards*, Springer, 2007.
- NIST, FIPS 197, *Advanced Encryption Standard (AES)*, the S-box table and the example key.
