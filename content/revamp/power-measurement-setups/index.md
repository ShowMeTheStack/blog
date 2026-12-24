---
title: "How Power Is Measured in Research: Shunts, Probes, Sampling, Alignment and Filtering"
slug: "power-measurement-setups"
date: "2026-12-24"
updated: "2026-12-24"
description: "Before any power analysis, the current a chip draws has to become clean, comparable traces. This chapter follows the measurement chain from the shunt resistor to the oscilloscope and then averages, filters and aligns simulated traces, measuring how much each step helps."
tags: [hardware-security, side-channels, power-analysis, measurement, sampling, trace-alignment, filtering, dynamic-time-warping]
series: "hardware-security"
series_order: 107
teaches: [hws-measurement-chain, hws-sampling-and-bandwidth, hws-trace-alignment, hws-trace-filtering-and-averaging]
mentions: [hws-snr, hws-hw-and-hd-models, hws-cpa, hws-em-analysis, hws-random-delays, hws-tvla]
prerequisites: [why-power-leaks]
merged_from: []
---

A power analysis attack works on traces: lists of numbers that record the current a chip draws while it computes. Turning that current into numbers is a job of its own. Someone has to put a sensor in the supply path, amplify a signal of a few millivolts, sample it fast enough, start every capture at the same moment of the computation, and clean up what arrives. Each step adds noise or distortion, and the number of traces an attack needs grows with the noise. Evaluation laboratories spend as much care on this chain as on the statistics, and several countermeasures in later chapters work by spoiling one of its steps.

This chapter follows the chain as published research and test methodologies describe it: the shunt resistor and the probes, the oscilloscope's sampling rate, bandwidth and resolution, the trigger and the clock. It then runs the three processing steps that make traces usable, namely averaging, filtering and alignment, on simulated traces from a small device model, and measures how much each one helps. No real device is measured.

**Prerequisites:** [Why power leaks](/why-power-leaks), for why the current a circuit draws depends on the bits it switches and for the Hamming weight $\mathrm{HW}(v)$ of a byte.

## The measurement chain {#chain}

Figure 1 shows the parts of a typical laboratory setup. A PC sends a plaintext to the target device and reads back the ciphertext. While the device computes, its supply current flows through a small resistor called a **shunt**, and the voltage across the shunt is the signal. An amplifier raises it, an oscilloscope samples it, and a **trigger** signal tells the oscilloscope when to start. The captured trace goes back to the PC together with the plaintext, and the loop repeats thousands or millions of times.

![The measurement chain. A PC sends plaintexts to the target device and reads ciphertexts back. The device's current flows through a shunt resistor to ground; the voltage across it passes through an amplifier to the oscilloscope. A trigger line from the device starts each capture. A clock source drives the device and, dashed, can also drive the scope's sampling. The scope returns traces to the PC.](figures/measurement-chain.svg)

*Figure 1. The parts of a power measurement setup and the signals between them.*

**The shunt.** Kocher, Jaffe and Jun, who introduced power analysis in 1999 (CRYPTO), measured power by inserting a small resistor, for example 50 Ω, in series with the power or ground input of the device; the voltage across the resistor divided by its resistance is the current. The shunt can sit on the supply side or on the ground side. On the ground side one end of the shunt is at ground, so an ordinary oscilloscope probe measures it directly. On the supply side both ends sit at the supply voltage, so the measurement needs a differential probe or a blocking capacitor that removes the constant part.

The size of the shunt is a trade-off. Take a device that draws 20 mA on average from a 3.3 V supply, where each extra 1 bit it handles costs 0.1 mA more. With a 10 Ω shunt:

$$
\begin{aligned}
\text{signal per bit} &= 0.1\ \text{mA} \times 10\ \Omega = 1\ \text{mV},\\
\text{voltage lost} &= 20\ \text{mA} \times 10\ \Omega = 0.2\ \text{V}.
\end{aligned}
$$

The device then runs at 3.1 V, about 6% below its supply. A larger shunt gives a larger signal but takes more voltage away from the device, and at some point the device stops working reliably. The test methodology of Goodwill, Jun, Jaffe and Rohatgi (2011), the origin of the leakage-assessment tests in a [later chapter](/leakage-assessment-tvla#procedure), therefore advises the largest shunt, up to 20 Ω, with which the device still functions. The same 20 mA through the 50 Ω of the 1999 paper would cost 1 V, so the right value depends on how much current the device draws.

The shunt also limits bandwidth. The device and its circuit board have capacitance between supply and ground, and together with the shunt it forms a low-pass filter with corner frequency $f_c = 1/(2\pi R C)$. With $R = 10\ \Omega$, a capacitance of 1 nF gives about 15.9 MHz, while 100 nF of decoupling capacitance gives about 159 kHz, far below the clock of most devices. Fast current changes then never reach the shunt as voltage, because the capacitance supplies them.

**Other sensors.** A current probe clamps around a wire and senses the magnetic field of the current, so nothing needs to be cut, and a near-field magnetic probe held over the chip does the same locally. Goodwill and co-authors accept either in place of the resistor if its bandwidth reaches at least the device's clock rate. Probes over the chip are the subject of [electromagnetic analysis](/electromagnetic-analysis).

**Amplifier and resolution.** The oscilloscope converts voltage to numbers with an analogue-to-digital converter (ADC) of $n$ bits, which splits its input range into $2^n$ steps. Suppose the device above draws its 20 mA through the 10 Ω shunt, so the signal is 200 mV plus variations of a few millivolts. An 8-bit ADC set to a range of 0 to 400 mV, enough to hold the constant part, has steps of

$$
q = \frac{400\ \text{mV}}{2^8} = 1.5625\ \text{mV},
$$

larger than the 1 mV that one bit produces. Removing the constant part first (the methodology recommends DC blocking or an offset) lets the same ADC use a range of $\pm 20$ mV, with steps of $40/256 = 0.15625$ mV, so one bit spans 6.4 steps. Rounding to the nearest step adds noise with standard deviation $q/\sqrt{12}$, about 0.045 mV here. The aim is to fill the ADC's range with the variations that carry information, and an amplifier helps when the signal is smaller than the oscilloscope's own noise.

**Trigger and clock.** Every capture must start at the same point of the computation. Research targets usually make this easy: the firmware raises an output pin when the operation begins, which is what the 2011 methodology suggests. The clock matters too. Kocher, Jaffe and Jun list the mismatch between the device clock and the sampling clock among the sources of noise, because each sample then falls at a slightly different moment of the clock cycle. O'Flynn and Chen's ChipWhisperer platform (COSADE 2014) derives the sampling clock from the device clock, a method called **synchronous sampling**, and reports that it greatly reduces the sample rate needed, reduces the data to store and improves the synchronisation of traces.

**Storage.** Kocher, Jaffe and Jun give the scale: a 1 ms operation sampled at 5 MHz yields a trace of $10^{-3} \times 5 \times 10^6 = 5000$ points. The same operation sampled at 1 GS/s, a rate their paper already mentions, gives $10^6$ samples, 1 MB per trace at one byte per sample, and 100 GB for 100,000 traces. Sampling rate is therefore a cost as well as a quality.

<Quiz id="q1" />

## Sampling rate and bandwidth {#sampling}

Two numbers describe how faithfully an oscilloscope records a fast signal: how often it samples and which frequencies its front end lets through.

**Sampling and aliasing.** A signal is exactly determined by its samples when it contains no frequency at or above half the sampling rate, the **Nyquist frequency**. A component above it does not disappear; it shows up at a lower frequency, an **alias**. A component at frequency $f$ sampled at rate $f_s$ looks like a component at $|f - k f_s|$ for the integer $k$ that brings it below $f_s/2$.

The current of a device clocked at 10 MHz changes sharply at every clock edge, so it contains the clock frequency and its harmonics, 20 MHz, 30 MHz and so on. Sampled at 40 MS/s, the Nyquist frequency is 20 MHz, and the 30 MHz harmonic appears at $|30 - 40| = 10$ MHz, right on top of the clock frequency. Figure 2 shows why: the samples of the 30 MHz wave are exactly the samples of a 10 MHz wave.

![A 30 MHz cosine sampled every 25 nanoseconds over 200 nanoseconds. The samples, drawn as dots, alternate 1, 0, -1, 0. A 10 MHz cosine drawn dashed passes through exactly the same dots.](figures/aliasing.svg)

*Figure 2. At 40 MS/s a 30 MHz component and a 10 MHz component give identical samples.*

<details><summary>Full program</summary>

```python title="aliasing.py"
import numpy as np

F_SIG = 30e6                                    # a 30 MHz component, e.g. the third harmonic of a 10 MHz clock
for fs in (100e6, 40e6):                        # two sampling rates, in samples per second
    n = np.arange(400)                          # 400 samples
    x = np.cos(2 * np.pi * F_SIG * n / fs)
    spectrum = np.abs(np.fft.rfft(x))
    f_seen = np.fft.rfftfreq(len(n), 1 / fs)[spectrum.argmax()]
    print(f"sampled at {fs / 1e6:.0f} MS/s (Nyquist {fs / 2e6:.0f} MHz): peak at {f_seen / 1e6:.1f} MHz")

n = np.arange(400)
x30 = np.cos(2 * np.pi * 30e6 * n / 40e6)
x10 = np.cos(2 * np.pi * 10e6 * n / 40e6)
print("30 MHz and 10 MHz give the same 400 samples at 40 MS/s:", bool(np.abs(x30 - x10).max() < 1e-9))
```

```text id="aliasing-out" output-of="aliasing"
sampled at 100 MS/s (Nyquist 50 MHz): peak at 30.0 MHz
sampled at 40 MS/s (Nyquist 20 MHz): peak at 10.0 MHz
30 MHz and 10 MHz give the same 400 samples at 40 MS/s: True
```

</details>

Once the samples are taken, no processing can tell the alias from a real 10 MHz component. Oscilloscopes are therefore built with a bandwidth well below the Nyquist frequency of their highest sampling rate, but most have no filter that follows the sampling rate: when a capture uses a lower rate to save memory, the evaluator has to switch on a bandwidth limit or add a low-pass filter, and the sampling rate is chosen well above twice the bandwidth because real filters roll off gradually.

**Bandwidth.** The analogue front end of the probe, amplifier and oscilloscope behaves roughly like a low-pass filter. Its bandwidth $B$ is the frequency at which a sine wave comes through with its power halved. For a first-order filter the time constant is $\tau = 1/(2\pi B)$, and the response to a sudden step is $1 - e^{-t/\tau}$. It reaches 10% at $t = \tau \ln(10/9)$ and 90% at $t = \tau \ln 10$, so it takes

$$
t_r = \tau \ln 9 = \frac{\ln 9}{2\pi B} \approx \frac{0.35}{B}
$$

to rise from 10% to 90% of its final value. A 5 MHz front end has a rise time of 70 ns, most of the 100 ns clock period of a 10 MHz device.

Limited bandwidth matters for side channels because it mixes neighbouring clock cycles. If the current pulse of one cycle decays through the front end with time constant $\tau$, the fraction still present one clock period $T = 1/f_{\text{clk}}$ later is

$$
e^{-T/\tau} = e^{-2\pi B / f_{\text{clk}}} .
$$

With $B$ equal to half the clock frequency the fraction is $e^{-\pi} \approx 4.3\%$, with $B = 0.8 f_{\text{clk}}$ it is about 0.66%, and with $B = 0.1 f_{\text{clk}}$ it is about 53%, so every sample then mixes the data of two cycles. The 2011 methodology sets minimum requirements in these terms: a bandwidth of at least 50% of the device clock for software implementations and at least 80% for hardware implementations, sampling at 5 times the bandwidth, and at least 8 bits of resolution. The formula suggests why hardware needs more: a hardware cipher does key-dependent work in every cycle, so whatever carries over from the previous cycle is noise for the cycle being attacked. For the 10 MHz device of this chapter the minimum is a 5 MHz bandwidth and 25 MS/s, which is only 2.5 samples per clock cycle; the simulations below use 100 MS/s, 10 samples per cycle, as research setups that oversample do.

<Quiz id="q2" />

<Quiz id="q3" />

## Averaging repeated captures {#averaging}

Even a good setup adds noise: thermal noise in the shunt and amplifier, interference picked up by the wires, the ADC's rounding, and the power of every other circuit on the chip. Kocher, Jaffe and Jun list electromagnetic radiation, thermal noise, the clock mismatch above and uncorrected misalignment of traces as the main sources. The quality of a sample is described by the [signal-to-noise ratio](/side-channel-fundamentals#snr), the variance of the part of the sample that depends on the data divided by the variance of everything else:

$$
\mathrm{SNR} = \frac{\mathrm{Var}(\text{signal})}{\mathrm{Var}(\text{noise})} .
$$

**The simulated device.** All experiments in this chapter use one small model. A device clocked at 10 MHz is sampled at 100 MS/s, so each clock cycle is 10 samples. In every cycle the device draws a current pulse that rises, peaks at the third sample with height 1 and decays; its height is a fixed amount for the instruction (an integer from 2 to 20) plus the Hamming weight of the byte the cycle handles. The oscilloscope adds Gaussian noise of standard deviation $\sigma$. A uniformly random byte has a Hamming weight with variance 2, so at the peak of the cycle that handles a target byte $v$, the SNR is $2/\sigma^2$.

To score a set of traces the programs compute the [Pearson correlation](/correlation-power-analysis#pearson) $\rho$ between that peak sample and the true $\mathrm{HW}(v)$, which the simulation knows. If the sample is $t = h + w$ with $h = \mathrm{HW}(v)$ and independent noise $w$, then $\mathrm{Cov}(h, t) = \mathrm{Var}(h)$ and

$$
\rho = \frac{\sigma_h}{\sqrt{\sigma_h^2 + \sigma_w^2}} = \frac{1}{\sqrt{1 + 1/\mathrm{SNR}}} .
$$

[Correlation power analysis](/correlation-power-analysis#theory) is built on this $\rho$, and the number of traces it needs grows roughly as $1/\rho^2$, so a higher $\rho$ means a cheaper attack or, for an evaluator, a more sensitive test.

The model and the processing steps of this chapter live in one small module, `tracesim`, which every later program imports. Its function `clean` builds noise-free traces from the model above, `corr_at` computes $\rho$ at every sample, and the other functions appear in the sections that use them.

<details><summary>Full program</summary>

```python title="tracesim.py" id="tracesim-full"
"""A simulated device and a simulated oscilloscope, plus the processing steps of the chapter (numpy only).

The device runs at 10 MHz and the scope samples at 100 MS/s, so one clock cycle is 10 samples. In every cycle the
device draws a current pulse whose height is a fixed amount for the operation plus the Hamming weight of the byte it
handles. The scope adds Gaussian noise. Everything is in arbitrary current units.
"""
import numpy as np

SPC = 10                                        # samples per clock cycle (100 MS/s / 10 MHz)
PULSE = np.array([(s / 2) * np.exp(1 - s / 2) for s in range(SPC)])   # rises, peaks at s = 2 with 1.0, decays
PEAK = 2                                        # the sample of a cycle where the pulse peaks
HW = np.array([bin(v).count("1") for v in range(256)])


def program(cycles, rng):
    """Fixed operation heights of a program: one integer from 2 to 20 per cycle."""
    return rng.integers(2, 21, cycles).astype(float)


def clean(ops, data):
    """Noise-free traces: rows are traces, cycle c carries ops[c] + HW(data[:, c])."""
    heights = ops[None, :] + HW[data]
    return (heights[:, :, None] * PULSE[None, None, :]).reshape(len(data), -1)


def moving_average(T, k):
    """Centred k-point moving average of every row (k odd), so the filter does not shift the trace in time."""
    kernel = np.ones(k) / k
    return np.array([np.convolve(row, kernel, mode="same") for row in T])


def corr_at(T, h):
    """Pearson correlation of every column of T with the prediction h."""
    hc = h - h.mean()
    Tc = T - T.mean(axis=0)
    return (hc @ Tc) / np.sqrt((hc @ hc) * (Tc ** 2).sum(axis=0))


def corr(a, b):
    a, b = a - a.mean(), b - b.mean()
    return (a @ b) / np.sqrt((a @ a) * (b @ b))


def align_static(ref, trace, lo, hi, max_shift):
    """Shift s in [-max_shift, max_shift] that best matches trace[lo+s:hi+s] to ref[lo:hi], and the score."""
    scores = [corr(ref[lo:hi], trace[lo + s:hi + s]) for s in range(-max_shift, max_shift + 1)]
    best = int(np.argmax(scores))
    return best - max_shift, scores[best]


def shift(trace, s):
    """Move a trace s samples to the left (s > 0) or right (s < 0), repeating the edge sample."""
    idx = np.clip(np.arange(len(trace)) + s, 0, len(trace) - 1)
    return trace[idx]


def dtw_path(r, t):
    """Dynamic time warping of t onto r with cost |r_i - t_j|: the total cost and the warp path [(i, j), ...]."""
    n, m = len(r), len(t)
    c = np.abs(r[:, None] - t[None, :])
    D = np.full((n + 1, m + 1), np.inf)
    D[0, 0] = 0.0
    for d in range(2, n + m + 1):               # cells on one anti-diagonal depend only on the two before it
        i = np.arange(max(1, d - m), min(n, d - 1) + 1)
        j = d - i
        D[i, j] = c[i - 1, j - 1] + np.minimum(np.minimum(D[i - 1, j - 1], D[i - 1, j]), D[i, j - 1])
    path, i, j = [], n, m
    while (i, j) != (0, 0):                     # walk back along the cheapest predecessors
        path.append((i - 1, j - 1))
        moves = ((D[i - 1, j - 1], i - 1, j - 1), (D[i - 1, j], i - 1, j), (D[i, j - 1], i, j - 1))
        _, i, j = min(moves)
    return D[n, m], path[::-1]


def elastic(r, t):
    """Elastic alignment: sample i of the result is the mean of the samples of t that the warp path maps to r[i]."""
    _, path = dtw_path(r, t)
    total, count = np.zeros(len(r)), np.zeros(len(r))
    for i, j in path:
        total[i] += t[j]
        count[i] += 1
    return total / count
```

</details>

**Why averaging helps.** If the same input is processed $m$ times, the data-dependent signal is the same in every capture and the noise is fresh each time. The mean of $m$ independent noise values with variance $\sigma^2$ has variance $\sigma^2/m$, so averaging the $m$ captures keeps the signal and divides the noise variance by $m$:

$$
\mathrm{SNR}_m = m \cdot \mathrm{SNR}, \qquad \sigma_m = \frac{\sigma}{\sqrt m} .
$$

The two conventions from the [side-channel chapter](/side-channel-fundamentals#snr) meet here. With SNR defined as a ratio of variances, as above, averaging 100 captures multiplies it by 100. If instead it is defined as a ratio of amplitudes (signal size over noise standard deviation), the gain is $\sqrt{100} = 10$. In decibels both are the same 20 dB, because power ratios use $10 \log_{10}$ and amplitude ratios use $20 \log_{10}$. Whenever an SNR is quoted, the definition has to come with it.

The program simulates 2000 different inputs with noise $\sigma = 6$, captures each input $m$ times, averages, and measures the remaining noise and the correlation at the leaking sample.

```python title="averaging.py"
import numpy as np
from tracesim import HW, PEAK, program, clean, corr_at

rng = np.random.default_rng(2026)               # fixed seed: the same traces on every run
SIGMA, INPUTS, LEAK = 6.0, 2000, 2              # noise, distinct inputs, the cycle that handles v
ops = program(5, rng)                           # a 5-cycle operation
data = rng.integers(0, 256, (INPUTS, 5))        # one byte per cycle; column 2 is the target v
C = clean(ops, data)                            # 2000 noise-free traces of 50 samples
j = LEAK * 10 + PEAK                            # the sample where the target's pulse peaks

print(f"seed 2026, sigma {SIGMA}, {INPUTS} inputs")
print("  m  noise sd  sigma/sqrt(m)  rho at leak  theory")
for m in (1, 4, 16, 64, 100):
    total = np.zeros_like(C)
    for _ in range(m):                          # m captures of every input, each with fresh noise
        total += C + rng.normal(0, SIGMA, C.shape)
    A = total / m                               # the averaged traces
    sd = (A - C).std()
    rho = corr_at(A, HW[data[:, LEAK]].astype(float))[j]
    theory = 1 / np.sqrt(1 + SIGMA**2 / (2 * m))
    print(f"{m:3d}  {sd:8.3f}  {SIGMA / np.sqrt(m):13.3f}  {rho:11.3f}  {theory:6.3f}")
```

```text id="averaging-out" output-of="averaging"
seed 2026, sigma 6.0, 2000 inputs
  m  noise sd  sigma/sqrt(m)  rho at leak  theory
  1     5.977          6.000        0.254   0.229
  4     3.000          3.000        0.417   0.426
 16     1.498          1.500        0.693   0.686
 64     0.748          0.750        0.882   0.883
100     0.599          0.600        0.922   0.921
```

The measured noise follows $\sigma/\sqrt m$ to within 0.4%, and the correlation follows the formula with $\mathrm{SNR}_m = 2m/\sigma^2$: from 0.25 for single captures to 0.92 for averages of 100. The theory column is $1/\sqrt{1 + \sigma^2/(2m)}$; the measured values scatter around it by a few hundredths because 2000 inputs give only an estimate of $\rho$.

![Left: 50 samples of one input over five clock cycles. A single capture is dominated by noise of standard deviation 6, while the average of 100 captures follows the noise-free trace closely. Right: the measured noise standard deviation after averaging 1, 4, 16, 64 and 100 captures, on a logarithmic axis, lies on the dashed curve 6 divided by the square root of m.](figures/averaging.svg)

*Figure 3. Averaging repeated captures of one input. The noise falls as one over the square root of the number of captures.*

**Limits of averaging.** Averaging only removes what changes from one capture to the next. Whatever repeats survives, and that includes the switching noise of other circuits that process the same input, for example the other S-boxes of a hardware AES: it is the same in every capture of that input, so $\mathrm{SNR}_m = m \cdot \mathrm{SNR}$ holds only for the electronic noise, the part that is fresh in each capture. Slow drift, for example a temperature change over a long campaign, is common to neighbouring captures and survives. The attacker must be able to repeat the same input, which a protocol with a fresh random nonce per run may forbid. Misaligned captures average into a smeared trace, as a later section shows. And a device that randomises its own computation on every run, with masking or a random order of operations, averages its own signal away together with the noise. The cost is plain: $m$ times as many captures for each averaged trace.

> [!DEEPER] Going deeper
> Averaging does not reduce the total number of captures an attack needs. With $\rho^2 = \mathrm{SNR}/(1 + \mathrm{SNR})$ and traces needed proportional to $1/\rho^2 = 1 + 1/\mathrm{SNR}$, an attack on averages of $m$ captures needs a number of distinct inputs proportional to $1 + 1/(m\,\mathrm{SNR})$ and therefore a total proportional to $m + 1/\mathrm{SNR}$ captures, never fewer than without averaging. What averaging saves is storage and computation, since the analysis handles $m$ times fewer traces, and it helps when the number of distinct inputs is limited, for example when the attacker can repeat a fixed input but cannot choose many different ones.

<Quiz id="q4" />

## Filtering {#filtering}

Averaging needs repeated inputs. Filtering works on a single trace by using the fact that neighbouring samples carry nearly the same signal. The simplest filter is the **moving average**: replace every sample by the mean of the $k$ samples centred on it. For white noise, which is independent from sample to sample, this divides the noise variance by $k$, exactly as averaging captures does. The signal survives as long as it changes slowly over $k$ samples; a pulse narrower than the window is flattened and mixed with its neighbours.

The frequency view says the same thing. The moving average is a low-pass filter: it passes slow variations and suppresses fast ones, with its first zero at $f_s / k$, which is 20 MHz for $k = 5$ at 100 MS/s. White noise spreads its power evenly over all frequencies up to the Nyquist frequency, while the device's signal sits mostly at the clock frequency and its first few harmonics. Removing the band where there is only noise improves the SNR. The same view suggests other filters: a band-pass filter around the clock frequency and its harmonics, or a narrow notch that removes a single interfering frequency such as a nearby switching regulator. A filter that runs forward in time delays the signal; the centred moving average and filters run forwards and then backwards have zero delay, which matters when filtered traces are compared with unfiltered ones.

The program filters 2000 simulated traces with noise $\sigma = 3$ by moving averages of increasing length.

```python title="filtering.py"
import numpy as np
from tracesim import HW, PEAK, program, clean, corr_at, moving_average

rng = np.random.default_rng(31)                 # fixed seed
SIGMA, N, LEAK = 3.0, 2000, 6                   # noise, traces, the cycle that handles v
ops = program(12, rng)
data = rng.integers(0, 256, (N, 12))            # a fresh random byte in every cycle of every trace
T = clean(ops, data) + rng.normal(0, SIGMA, (N, 120))
h = HW[data[:, LEAK]].astype(float)             # the correct prediction
j = LEAK * 10 + PEAK

print(f"seed 31, sigma {SIGMA}, {N} traces")
print(" k  noise sd  rho at leak")
for k in (1, 3, 5, 7, 9, 15, 21):
    F = moving_average(T, k)                    # centred k-point moving average
    noise_sd = (F - moving_average(clean(ops, data), k))[:, 30:90].std()
    print(f"{k:2d}  {noise_sd:8.3f}  {corr_at(F, h)[j]:11.3f}")
```

```text id="filtering-out" output-of="filtering"
seed 31, sigma 3.0, 2000 traces
 k  noise sd  rho at leak
 1     3.005        0.432
 3     1.739        0.601
 5     1.347        0.596
 7     1.139        0.597
 9     1.004        0.580
15     0.778        0.536
21     0.660        0.438
```

The noise falls as $\sigma/\sqrt k$ for every window, but the correlation does not keep rising. It climbs from 0.43 to about 0.60 for windows of 3 to 7 samples, which cover mostly the target cycle's pulse, and falls back to 0.44 at $k = 21$, where the window spans two whole cycles and mixes in the pulses of neighbouring cycles, whose bytes are unrelated to the target. The best filter matches the width of the feature it should keep. A wider filter loses signal faster than it removes noise.

![Left: samples 40 to 89 of one simulated trace, raw and after a 5-point moving average that keeps the shape of each clock pulse. Right: correlation at the leaking sample against filter length k: about 0.43 at k = 1, about 0.6 for k from 3 to 7, falling to about 0.44 at k = 21.](figures/filtering.svg)

*Figure 4. A short moving average raises the correlation; a long one mixes in neighbouring cycles.*

A related step is **compression**: add up the 10 samples of each clock cycle and keep one number per cycle. It is a moving average of length 10 followed by keeping every tenth value. It cuts storage and computation by a factor of 10 and works well for software on small processors, where each cycle does one thing, but it discards the shape within the cycle that a hardware implementation may need.

<Quiz id="q5" />

## Why traces are misaligned {#misalignment}

Averaging captures, filtering across traces and every statistical attack compare sample $j$ of one trace with sample $j$ of the others. That only makes sense if sample $j$ is the same moment of the computation in every trace. Several things break it:

- **Trigger jitter.** The trigger reaches the oscilloscope with a delay that varies by a few nanoseconds, and an output pin raised by firmware may itself move with interrupts or memory wait states.
- **Sampling phase.** Without synchronous sampling, each capture starts at a random point of the clock cycle.
- **Clock jitter.** A device running on its own internal oscillator, especially one designed to be unstable, stretches and shrinks its cycles from run to run.
- **Random delays.** Some implementations insert a random number of dummy cycles between operations precisely to break alignment, a [hiding countermeasure](/hiding-countermeasures#random-delays).

The cost is easy to estimate. Suppose the leak occupies a single sample and the trace's offset is equally likely to be any of $w$ positions. At a fixed sample, only a fraction $1/w$ of the traces show the leak, so the covariance with the prediction falls by $w$ while the variance of the sample stays about the same. The correlation falls by about $w$, and since traces needed grow as $1/\rho^2$, the attack needs about $w^2$ times as many traces. Offsets spread over 25 positions would cost a factor of about 625. A real pulse spreads over several samples, which softens the loss, but the averaged trace still smears into a blur, as the left half of Figure 5 shows.

## Static alignment by correlation {#static-alignment}

The cure for a constant offset is **static alignment**: shift every trace so that a distinctive part of it lines up with the same part of a reference trace. The steps are:

1. Choose a reference trace and a window in it that contains a distinctive pattern, for example the first rounds of the computation.
2. For each other trace and each candidate shift $s$ within a search range, compute the Pearson correlation between the reference window and the trace's samples in the window moved by $s$.
3. Shift the trace by the $s$ with the highest correlation.

A tiny example: the reference pattern is $(1, 4, 2)$ and a new trace reads $(0, 1, 1, 4, 2, 0)$. Sliding the pattern over positions 0 to 3 of the trace gives correlations 0.756, $-0.189$, 1.000 and $-0.327$, so the pattern sits at position 2. The example also shows a hazard: the wrong position 0 still scores 0.756. Power traces are full of similar shapes, one per clock cycle, and with a weak pattern or heavy noise the best score can fall one whole cycle off, an error called a cycle slip. A longer window with more distinctive features prevents it.

The program simulates 1000 traces of 30 clock cycles with noise $\sigma = 2$, starts each capture up to 12 samples early or late, and aligns every trace on samples 40 to 119 of the first trace.

```python title="align.py"
import numpy as np
from tracesim import HW, PEAK, program, clean, corr_at, align_static, shift

rng = np.random.default_rng(7)                  # fixed seed
SIGMA, N, LEAK, M = 2.0, 1000, 15, 12           # noise, traces, leak cycle, largest trigger offset
ops = program(30, rng)
data = rng.integers(0, 256, (N, 30))
jitter = rng.integers(-M, M + 1, N)             # trigger jitter: each capture starts up to 12 samples off
T = np.array([shift(row, s) for row, s in zip(clean(ops, data), jitter)])
T += rng.normal(0, SIGMA, T.shape)
h, j = HW[data[:, LEAK]].astype(float), LEAK * 10 + PEAK

found = np.array([align_static(T[0], t, 40, 120, 2 * M)[0] for t in T])   # pattern: samples 40-119 of trace 0
A = np.array([shift(t, s) for t, s in zip(T, found)])
print(f"seed 7, sigma {SIGMA}, {N} traces, offsets -{M}..{M} samples")
print(f"shift found exactly: {(found == jitter[0] - jitter).sum()} of {N}")
for name, X in (("raw", T), ("aligned", A)):
    r = corr_at(X, h)
    print(f"{name:>7}: best rho {r.max():.3f} at sample {r.argmax()}, mean trace peak {X.mean(0).max():.2f}")
```

```text id="align-out" output-of="align"
seed 7, sigma 2.0, 1000 traces, offsets -12..12 samples
shift found exactly: 1000 of 1000
    raw: best rho 0.111 at sample 156, mean trace peak 11.00
aligned: best rho 0.571 at sample 157, mean trace peak 24.04
```

Every shift is found exactly. Before alignment the best correlation anywhere in the trace is 0.111; after it, 0.571, close to the $1/\sqrt{1 + 4/2} \approx 0.577$ that perfectly aligned traces with $\sigma = 2$ should give. The leak moves from sample 152 of the noise-free trace to 157 because the traces are now aligned to the first trace, whose capture started 5 samples early. By the $1/\rho^2$ rule, alignment cut the traces an attack would need by a factor of about $(0.571/0.111)^2 \approx 26$.

![Ten simulated captures between samples 120 and 189. Left, raw: the clock pulses of different captures fall at different samples and the mean over all traces is a smeared line between about 5 and 10. Right, after static alignment: the pulses coincide and the mean shows sharp peaks up to about 23.](figures/alignment.svg)

*Figure 5. The same captures before and after static alignment, with the mean of all 1000 in black.*

> [!DEEPER] Going deeper
> Correlation can only find whole-sample shifts, and it costs one correlation per candidate shift. Homma, Nagashima, Imai, Aoki and Satoh (CHES 2006) aligned traces with phase-only correlation instead: take the Fourier transforms of the two windows, keep only the phase of their cross-spectrum, and transform back. A pure shift then gives a single sharp peak at the offset, and fitting the shape of that peak estimates the shift to a fraction of a sample. All shifts are scored at once with fast Fourier transforms, and the method also tolerates differences in amplitude between traces, because the magnitude is discarded. The authors used it to improve power and electromagnetic attacks in the presence of the small timing differences that sample-level alignment leaves behind.

## Elastic alignment {#elastic}

Static alignment assumes one shift fits the whole trace. Random delays and an unstable clock break that assumption: each part of the trace moves by a different amount, so a window aligned at the start leaves later parts misaligned. Van Woudenberg, Witteman and Bakker (CT-RSA 2011) answered with **elastic alignment**, which warps each trace onto a reference non-linearly, stretching and squeezing different parts by different amounts. It builds on dynamic time warping, an algorithm from speech recognition.

**Dynamic time warping.** Given a reference $r_0, \dots, r_{n-1}$ and a trace $t_0, \dots, t_{m-1}$, a **warp path** is a sequence of matched pairs $(i, j)$ that starts at $(0, 0)$, ends at $(n-1, m-1)$, and at each step advances $i$, $j$ or both by one. Its cost is the sum of $|r_i - t_j|$ over its pairs. The cheapest path is found by filling a table $D$, where $D(i, j)$ is the cheapest cost of matching the first $i+1$ reference samples with the first $j+1$ trace samples:

$$
\begin{aligned}
D(i, j) = {} & |r_i - t_j|\\
& + \min\big(D(i-1, j-1),\\
& \qquad D(i-1, j),\ D(i, j-1)\big),
\end{aligned}
$$

and then walking back from the last cell along the cheapest predecessors. Figure 6 works it for the reference $(0, 4, 1, 0, 0)$ and the trace $(0, 0, 3, 1, 0)$, which is the same shape arriving one sample late with a slightly lower peak. The path matches the first reference sample with the first two trace samples, the peak 4 with the peak 3 (cost 1), and the last two reference samples with the last trace sample, for a total cost of 1. This trace is a pure one-sample shift, which static alignment would also fix; the same procedure works unchanged when different parts of a trace move by different amounts.

![A 5 by 5 table of accumulated costs. Rows are the reference samples 0, 4, 1, 0, 0 and columns the trace samples 0, 0, 3, 1, 0. The warp path, shaded, runs through cells with accumulated costs 0, 0, 1, 1, 1, 1 from the top-left to the bottom-right corner.](figures/dtw.svg)

*Figure 6. Dynamic time warping of a trace onto a reference: the shaded warp path has total cost 1.*

The core of the algorithm is short. The program fills the table one anti-diagonal at a time, because all cells on an anti-diagonal depend only on the two anti-diagonals before it, and then walks the path back.

```python id="dtw-core"
def dtw_path(r, t):
    """Dynamic time warping of t onto r with cost |r_i - t_j|: the total cost and the warp path [(i, j), ...]."""
    n, m = len(r), len(t)
    c = np.abs(r[:, None] - t[None, :])
    D = np.full((n + 1, m + 1), np.inf)
    D[0, 0] = 0.0
    for d in range(2, n + m + 1):               # cells on one anti-diagonal depend only on the two before it
        i = np.arange(max(1, d - m), min(n, d - 1) + 1)
        j = d - i
        D[i, j] = c[i - 1, j - 1] + np.minimum(np.minimum(D[i - 1, j - 1], D[i - 1, j]), D[i, j - 1])
    path, i, j = [], n, m
    while (i, j) != (0, 0):                     # walk back along the cheapest predecessors
        path.append((i - 1, j - 1))
        moves = ((D[i - 1, j - 1], i - 1, j - 1), (D[i - 1, j], i - 1, j), (D[i, j - 1], i, j - 1))
        _, i, j = min(moves)
    return D[n, m], path[::-1]
```

**From a warp path to an aligned trace.** Elastic alignment produces a trace with the reference's length: sample $i$ of the result is the mean of all trace samples that the path matches to $r_i$. In the example the aligned trace is $(0, 3, 1, 0, 0)$, the trace's own values on the reference's time axis. Several trace samples matched to one reference sample are averaged, which compresses stretched parts and filters them a little; one trace sample matched to several reference samples is repeated.

**Cost.** Filling the table takes $n \times m$ steps per trace: for traces of 420 samples, 176,400 cells per trace and 88.2 million for 500 traces. Real traces have tens of thousands of samples, so van Woudenberg and co-authors used FastDTW, Salvador and Chan's approximation (Intelligent Data Analysis, 2007) that finds a near-optimal path in time and memory linear in the trace length by solving a coarsened problem first and refining the path within a narrow radius around it.

The program simulates 500 traces of a 32-cycle operation in which 0 to 3 dummy cycles are inserted after cycles 8, 16 and 24, plus a trigger jitter of up to 5 samples. Two bytes leak: $v_1$ in cycle 4, before any delay, and $v_2$ in cycle 28, after all three. It compares the raw traces, static alignment on samples 20 to 74 of the first trace, and static alignment followed by elastic alignment.

<details><summary>Full program</summary>

```python title="elastic.py"
"""Random delays: static alignment fixes one part of the trace, elastic alignment fixes all of it."""
import numpy as np
from tracesim import HW, PULSE, PEAK, SPC, corr_at, align_static, shift, elastic

rng = np.random.default_rng(5)                  # fixed seed
SIGMA, N, CYCLES, L = 2.0, 500, 32, 420         # noise, traces, program cycles, samples captured
ops = rng.integers(2, 21, CYCLES).astype(float)
LEAKS, BREAKS = (4, 28), (8, 16, 24)            # cycles that handle v1 and v2; delays come after these
T, pos = np.zeros((N, L)), np.zeros((N, 2), int)
data = rng.integers(0, 256, (N, CYCLES))
for n in range(N):
    heights, where = [], {}
    for c in range(CYCLES):
        if c in BREAKS:                         # 0 to 3 dummy cycles of random work
            r = rng.integers(0, 4)
            heights += list(rng.integers(2, 21, r) + HW[rng.integers(0, 256, r)])
        where[c] = len(heights)
        heights.append(ops[c] + HW[data[n, c]])
    wave = np.concatenate([h * PULSE for h in heights])
    T[n, :len(wave)] = wave
    j = rng.integers(-5, 6)                     # trigger jitter
    T[n] = shift(T[n], j)
    pos[n] = [where[c] * SPC + PEAK - j for c in LEAKS]
T += rng.normal(0, SIGMA, T.shape)

ref = T[0]
S = np.array([shift(t, align_static(ref, t, 20, 75, 10)[0]) for t in T])
E = np.array([elastic(ref, t) for t in S])            # static first, then elastic
print(f"seed 5, sigma {SIGMA}, {N} traces, 0-3 dummy cycles after cycles {BREAKS}, jitter -5..5")
print(f"delay of trace 0 before v2: {pos[0, 1] - pos[0, 0] - (LEAKS[1] - LEAKS[0]) * SPC} samples")
for name, X in (("raw", T), ("static", S), ("elastic", E)):
    r = [corr_at(X, HW[data[:, i]].astype(float)) for i in (LEAKS[0], LEAKS[1])]
    print(f"{name:>8}: rho v1 {r[0][pos[0, 0]]:.3f}, rho v2 {r[1][pos[0, 1]]:.3f}")
```

</details>

```text id="elastic-out" output-of="elastic"
seed 5, sigma 2.0, 500 traces, 0-3 dummy cycles after cycles (8, 16, 24), jitter -5..5
delay of trace 0 before v2: 30 samples
     raw: rho v1 0.078, rho v2 0.063
  static: rho v1 0.560, rho v2 0.067
 elastic: rho v1 0.451, rho v2 0.523
```

The correlations are taken at the samples where the reference trace handles each byte. Raw, both leaks are lost. Static alignment recovers $v_1$, which lies inside the aligned window, but leaves $v_2$ at 0.067, because every trace carries a different number of dummy cycles before it. Elastic alignment recovers $v_2$ to 0.523. It also lowers $v_1$ from 0.560 to 0.451, and the reason is instructive: the warp path is chosen to make the trace look like the reference, so where traces were already aligned it sometimes matches a sample to a neighbour whose value happens to be closer, and the data-dependent part of the sample is exactly what differs between traces. Elastic alignment is the tool for traces that no single shift can align. Where one shift suffices, static alignment is better, and the two are often combined as here.

<Quiz id="q6" />

<Quiz id="q7" />

## What defenders and evaluators take from the chain {#defender}

Each step of the chain has a countermeasure that works against it, and each countermeasure has a processing step that answers it, at a price.

- **Noise against averaging and filtering.** A [noise generator](/hiding-countermeasures#noise) or parallel activity lowers the SNR. If the noise is independent from run to run, averaging $m$ captures buys it back at a cost of $m$ captures each, so noise raises the attacker's cost by a constant factor rather than stopping the attack.
- **Random delays and unstable clocks against alignment.** Delays force elastic alignment, which costs computation and, as the simulation showed, some of the signal. Their cost for the defender is time: each dummy cycle slows the device.
- **Internal clocks against synchronous sampling.** A device that generates its own clock prevents the attacker from feeding it a clock and sampling in step with it. Synchronous capture then has to recover the clock from the measured signal, which is harder.
- **On-chip regulation and decoupling against the shunt.** Capacitance and voltage regulation on the chip filter the current before it reaches any external measurement point, which lowers the signal. This is one reason electromagnetic probes placed over the chip are used instead.

For an evaluator the lesson runs the other way. A device that survives an evaluation made with a poor setup has proved little, which is why the 2011 methodology sets minimum bandwidth, sampling rate and resolution before any test begins, and why an evaluation report states its setup, the number of traces, and every averaging, filtering and alignment step applied. The [leakage assessment chapter](/leakage-assessment-tvla) builds its tests on traces measured this way, and [simple power analysis](/simple-power-analysis), the next chapter, starts reading operations from a single one.

## A last exercise {#exercise}

A hardware AES runs at 24 MHz. An evaluator wants to meet the minimum requirements of the 2011 methodology and then estimate how many repeated captures of each input are needed. At the sample of interest the data-dependent signal has variance 2 and the noise has standard deviation 8, in the same units, all of it electronic noise that is independent from one capture to the next. What bandwidth and sampling rate are needed, how many samples per clock cycle does that give, and how many captures must be averaged for the correlation at that sample to reach 0.7?

> [!SOLUTION] Show solution
>
> 1. A hardware implementation needs a bandwidth of at least 80% of the clock and samples at 5 times the bandwidth:
>
>    $$
>    \begin{aligned}
>    B &\ge 0.8 \times 24 = 19.2\ \text{MHz},\\
>    f_s &\ge 5 \times 19.2 = 96\ \text{MS/s}.
>    \end{aligned}
>    $$
>
> 2. That is $96/24 = 4$ samples per clock cycle, and the carry-over from one cycle to the next is $e^{-2\pi \times 0.8} \approx 0.66\%$.
>
> 3. Averaging $m$ captures gives $\mathrm{SNR}_m = 2m/64$. The correlation reaches 0.7 when
>
>    $$
>    \begin{aligned}
>    \frac{1}{1 + 32/m} &\ge 0.7^2 = 0.49,\\
>    \frac{32}{m} &\le \frac{1}{0.49} - 1 \approx 1.0408 .
>    \end{aligned}
>    $$
>
> 4. So $m \ge 32/1.0408 \approx 30.7$, and the evaluator must average at least 31 captures of each input.

<Quiz id="q8" />

## Sources {#sources}

- Kocher, Jaffe and Jun, "Differential Power Analysis", CRYPTO 1999.
- Goodwill, Jun, Jaffe and Rohatgi, "A testing methodology for side-channel resistance validation", NIST Non-Invasive Attack Testing Workshop, 2011.
- O'Flynn and Chen, "ChipWhisperer: An Open-Source Platform for Hardware Embedded Security Research", COSADE 2014.
- Homma, Nagashima, Imai, Aoki and Satoh, "High-Resolution Side-Channel Attack Using Phase-Based Waveform Matching", CHES 2006.
- van Woudenberg, Witteman and Bakker, "Improving Differential Power Analysis by Elastic Alignment", CT-RSA 2011.
- Salvador and Chan, "Toward accurate dynamic time warping in linear time and space", Intelligent Data Analysis, 2007.
- Mangard, Oswald and Popp, *Power Analysis Attacks: Revealing the Secrets of Smart Cards*, Springer, 2007.
