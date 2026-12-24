---
title: "Power and EM Analysis in Interview Questions"
slug: "power-and-em-analysis-interview-questions"
date: "2026-12-24"
updated: "2026-12-24"
description: "Thirty interview questions on power and electromagnetic analysis: leakage models, measurement, SPA, DPA and CPA, trace counts and TVLA, profiled attacks, EM probes, masking, hiding and software-visible power channels, each with a worked answer that links to the chapter teaching it."
tags: [hardware-security, interview-questions, power-analysis, em-analysis, side-channels, cpa, tvla, masking, hiding]
series: "hardware-security"
series_order: 120
teaches: [hws-question-bank-power-and-em-analysis]
mentions: [hws-cmos-dynamic-power, hws-spa, hws-cpa, hws-tvla, hws-ml-profiled-attack, hws-boolean-masking]
prerequisites: [software-visible-power-channels]
merged_from: []
---

Interviews for side-channel evaluation, secure-hardware design and smart-card security roles ask about power analysis in a predictable order. They start with why a chip's current depends on its data, move to the attacks that read a key from that dependence, ask how many traces an attack needs and how an evaluator decides that a device leaks, and end with the countermeasures and what each one costs. This chapter collects thirty questions on Part XII of the course in that order. Each question comes first and its full answer sits in a box underneath, so you can work on paper before you compare. Every answer links to the chapter that teaches the idea in depth.

Three short Python programs compute the numbers that need more than a line of arithmetic. Their traces are simulated from a leakage model with a fixed seed, and no real device is measured. The questions grow harder within each group, and the last one is a whiteboard design that draws on all of them.

**Prerequisites:** Part XII of this series, ending with [power leaks without a probe](/software-visible-power-channels).

## Where the leak comes from {#leakage}

The first two questions connect the physics of a CMOS chip to the leakage models that every later attack uses. An interviewer who hears a vague answer here will doubt the rest.

### Question 1. Does a lower supply voltage stop the leak? {#dynamic-power}

A small core has a total switched capacitance of 200 pF and an average activity factor of 0.1, and it runs at 50 MHz from a 1.2 V supply. What is its dynamic power, and what is its energy per cycle? The designer lowers the supply to 0.9 V at the same frequency. By how much does the power fall, and does this reduce what an attacker learns?

> [!SOLUTION] Show solution
>
> 1. The dynamic power is $P = \alpha C V_{DD}^2 f$, where $\alpha$ is the probability that a node rises from 0 to 1 in a cycle ([dynamic power](/why-power-leaks#dynamic-power)):
>
>    $$
>    \begin{aligned}
>    P &= 0.1 \times 200\ \text{pF}\\
>    &\quad \times (1.2\ \text{V})^2 \times 50\ \text{MHz}\\
>    &= 1.44\ \text{mW},
>    \end{aligned}
>    $$
>
>    and the energy per cycle is $P/f = 28.8$ pJ.
> 2. Power grows with the square of the supply voltage. The factor is $(0.9/1.2)^2 = 0.5625$, so the power becomes 0.81 mW, a drop of 43.75%.
> 3. The leak is the difference between cycles in which more or fewer nodes rise. Each rise costs $C V_{DD}^2$, so this difference shrinks by the same factor of 0.5625, and the relative variation of the power with the data stays the same. If the measurement noise does not change, the signal variance falls to $0.5625^2 \approx 0.316$ of its old value, and the attacker needs about 3.16 times as many traces. A lower voltage buys a constant factor and leaves the dependence on the data in place.
> 4. A common slip concerns $\alpha$. Some textbooks count every transition, rises and falls, and write $P = \tfrac12 \alpha C V_{DD}^2 f$. With that convention random data has $\alpha = 0.5$ instead of 0.25. Both conventions give the same power, and mixing them gives a factor of two error.

### Question 2. Hamming weight or Hamming distance? {#hw-or-hd}

Three circuits handle a byte $v$. A hardware register holding 0x5a is overwritten with 0x3c at a clock edge. A microcontroller bus is precharged to all ones before each transfer of $v$. A second bus is precharged to the constant 0x33 before each transfer. Which leakage model fits each circuit, and what does correlation power analysis with the plain Hamming weight $\mathrm{HW}(v)$ see on the two buses?

> [!SOLUTION] Show solution
>
> 1. A register draws current at the clock edge for the bits that change, so it follows the Hamming distance between the old and the new value: $\mathrm{HD}(\mathtt{0x5a}, \mathtt{0x3c}) = \mathrm{HW}(\mathtt{0x66}) = 4$ ([which model fits which circuit](/why-power-leaks#which-model)).
> 2. A bus precharged to all ones discharges the lines where $v$ has a 0, so $8 - \mathrm{HW}(v)$ lines switch. This is the Hamming-weight model with a negative slope. Its correlation with $\mathrm{HW}(v)$ is $-1$, and an attack that ranks guesses by $|r|$ works unchanged.
> 3. A bus precharged to 0x33 switches $\mathrm{HD}(v, \mathtt{0x33}) = \mathrm{HW}(v \oplus \mathtt{0x33})$ lines. Each bit where the reference is 0 adds $+\tfrac14$ to the covariance with $\mathrm{HW}(v)$, and each bit where it is 1 adds $-\tfrac14$. The reference has four ones and four zeros, so the covariance is 0, and the plain Hamming-weight model finds nothing however many traces it gets. The program below confirms this over all 256 byte values.
> 4. Brier, Clavier and Olivier's model (CHES 2004) covers this case: the leak is the Hamming distance from an unknown but constant reference state $R$. The attacker predicts $\mathrm{HD}(v, R)$, which means guessing $R$ together with the key, or choosing a target whose previous value she can compute.
> 5. In a hardware AES the standard target is the last round. The state register goes from the input of the last round to the ciphertext, and the distance between a ciphertext byte and the register byte it overwrites follows from the ciphertext and a guess of one last-round key byte through the inverse S-box ([choosing the leakage model](/correlation-power-analysis#model-choice)).
>
>    ```python id="models-q"
>    # Exhaustive checks over all 256 byte values, so there is no randomness: how strongly the
>    # leakage predictions of two key guesses agree, before and after the AES S-box.
>    import numpy as np
>    from aes_sbox import S, HW
>
>    x = np.arange(256)                     # every value of p XOR k, each once
>    rho = lambda a, b: round(np.corrcoef(a, b)[0, 1], 4) + 0.0    # + 0.0 prints -0.0 as 0.0
>
>    print(f"S(0x00) = {S[0]:#04x}, S(0x53) = {S[0x53]:#04x}")
>    print(f"before the S-box, guess off by one bit:  rho = {rho(HW[x], HW[x ^ 1]):+.4f}")
>    print(f"before the S-box, complemented guess:   rho = {rho(HW[x], HW[x ^ 0xFF]):+.4f}")
>    ghost = max(abs(rho(HW[S[x]], HW[S[x ^ e]])) for e in range(1, 256))
>    print(f"after the S-box, largest |rho| of a wrong guess: {ghost:.4f}")
>    print(f"HW(v) against HD(v, 0x33): rho = {rho(HW[S], HW[S ^ 0x33]):+.4f}")
>    print(f"HW(v) against HD(v, 0xff): rho = {rho(HW[S], HW[S ^ 0xFF]):+.4f}")
>    print(f"bit 0 of v against HW(v):  rho = {rho(S & 1, HW[S]):+.4f}")
>    ```
>
>    ```text id="models-out" output-of="models_q"
>    S(0x00) = 0x63, S(0x53) = 0xed
>    before the S-box, guess off by one bit:  rho = +0.7500
>    before the S-box, complemented guess:   rho = -1.0000
>    after the S-box, largest |rho| of a wrong guess: 0.2305
>    HW(v) against HD(v, 0x33): rho = +0.0000
>    HW(v) against HD(v, 0xff): rho = -1.0000
>    bit 0 of v against HW(v):  rho = +0.3536
>    ```
>
> 6. The first line checks the S-box against the standard's table. The middle lines belong to [Question 9](#why-sbox) and the last line to [Question 12](#rho-theory).

<details><summary>Full program</summary>

The program imports the S-box and the table of Hamming weights from this small helper module, which builds the S-box from its definition.

```python id="aes-sbox"
# The AES S-box built from its definition (FIPS 197), and the Hamming weight of every byte.
import numpy as np


def gmul(a, b):                        # multiplication in GF(2^8), AES polynomial 0x11b
    r = 0
    while b:
        if b & 1:
            r ^= a
        a = (a << 1) ^ (0x11B if a & 0x80 else 0)
        b >>= 1
    return r


def sbox(x):                           # inverse in GF(2^8), then the affine map
    inv = next((y for y in range(256) if gmul(x, y) == 1), 0)
    rot = lambda v, n: ((v << n) | (v >> (8 - n))) & 0xFF
    return inv ^ rot(inv, 1) ^ rot(inv, 2) ^ rot(inv, 3) ^ rot(inv, 4) ^ 0x63


S = np.array([sbox(x) for x in range(256)])
HW = np.array([bin(x).count("1") for x in range(256)])
```

</details>

<Quiz id="q1" />

## Measuring and aligning traces {#measurement}

Measurement questions separate candidates who have used an oscilloscope from those who have only read about one. Each of the three below has a number to compute and a practical reason behind it.

### Question 3. What does a 100 MS/s capture show of a 24 MHz clock? {#aliasing}

A device clocked at 24 MHz is sampled at 100 MS/s with no anti-aliasing filter in front of the analogue-to-digital converter. At what frequency does the third harmonic of the clock appear in the samples? A colleague argues that 50 MS/s would be enough because it is more than twice the clock frequency. What is wrong with the argument?

> [!SOLUTION] Show solution
>
> 1. Sampling at $f_s = 100$ MS/s represents frequencies up to the Nyquist frequency $f_s/2 = 50$ MHz. A component above it folds back to $|f - k f_s|$ for the nearest multiple $k f_s$ ([sampling rate and bandwidth](/power-measurement-setups#sampling)).
> 2. The third harmonic is at $3 \times 24 = 72$ MHz, so it appears at $|72 - 100| = 28$ MHz. The fifth harmonic, at 120 MHz, appears at 20 MHz. Both land on top of whatever the attacker wanted to see at those frequencies.
> 3. The argument applies the Nyquist rule to the clock's fundamental frequency. The current drawn in a cycle is a short pulse right after the clock edge, so its spectrum has strong harmonics of the clock, and the data-dependent part sits in the shape of that pulse. Two samples per cycle can miss the pulse entirely.
> 4. Practice is to put an analogue low-pass filter below the Nyquist frequency, so that nothing folds onto the band of interest, and to sample several times per clock cycle; 100 MS/s gives about 4.17 samples per cycle here. Synchronous capture, with the sampling clock derived from the device clock, places every sample at the same phase of every cycle.

### Question 4. Does averaging repeated captures save traces? {#averaging}

At the sample of interest the signal variance is 2 and the noise has standard deviation 4, independent from capture to capture. You capture each input 8 times and average. What correlation does the correct key reach before and after averaging? Using Mangard's formula at 99% against one wrong key, how many captures does each approach need in total?

> [!SOLUTION] Show solution
>
> 1. Before averaging, $\mathrm{SNR} = 2/16 = 0.125$ and $\rho = 1/\sqrt{1 + 1/\mathrm{SNR}} = 1/3$ ([how strong the correct correlation can be](/correlation-power-analysis#theory)).
> 2. Averaging 8 independent captures divides the noise variance by 8, to 2. Then $\mathrm{SNR} = 1$ and $\rho = 1/\sqrt 2 \approx 0.707$ ([averaging repeated captures](/power-measurement-setups#averaging)).
> 3. Mangard's formula, worked in [Question 13](#mangard), gives 94 traces for $\rho = 1/3$ and 17 averaged traces for $\rho = 0.707$. The averaged traces cost $17 \times 8 = 136$ captures.
> 4. Averaging does not reduce the number of captures. For a small SNR the formula is close to $N \propto 1/\mathrm{SNR}$, so multiplying the SNR by $n$ divides the traces by $n$ and leaves the captures the same; at a larger SNR, as here, it costs more. Averaging pays off in other ways: fewer traces to store, align and process, and a usable signal when the attacker can submit only a few distinct inputs, as in simple power analysis of one operation.
> 5. Averaging removes only noise that changes from one repeat to the next. Other logic that does the same work for the same input draws the same current in every repeat, and averaging leaves that switching noise in place, as [Question 3 of the timing and cache questions](/timing-and-cache-attacks-interview-questions#snr) works out with numbers.

### Question 5. Traces that do not line up {#alignment}

A random delay places the leaking operation at one of five positions, each equally likely, and the attacker watches one fixed sample. By what factor does the number of traces grow compared with aligned traces? When does static alignment fix the problem, and when is elastic alignment needed?

> [!SOLUTION] Show solution
>
> 1. The watched sample holds the leak in one trace out of 5. The covariance with the correct prediction falls by a factor of 5 while the variance of the sample stays about the same, so $\rho$ falls by 5 and the traces grow by $5^2 = 25$ ([why traces are misaligned](/power-measurement-setups#misalignment)).
> 2. Summing the five candidate samples keeps the full covariance but adds the noise of five samples, so $\rho$ falls only by $\sqrt 5$ and the factor drops to 5. Clavier, Coron and Dabbous introduced this integration in 2000 (CHES).
> 3. Static alignment picks a reference pattern and slides each trace to the shift that maximises its cross-correlation with the reference. It works when the whole trace moves by one offset, as with trigger jitter ([static alignment](/power-measurement-setups#static-alignment)).
> 4. When delays are inserted between operations, or the clock frequency wanders, different parts of a trace move by different amounts. Elastic alignment, from van Woudenberg, Witteman and Bakker (CT-RSA 2011), warps each trace onto a reference with dynamic time warping, and the FastDTW approximation keeps the cost linear in the trace length ([elastic alignment](/power-measurement-setups#elastic)).
> 5. Elastic alignment does not always give the higher correlation. A warp can match noise to noise, and with a clean reference a single shift sometimes does better, so an evaluator compares both on the same traces.

<Quiz id="q2" />

## Simple power analysis {#spa}

Simple power analysis reads a secret from the sequence of operations in one trace or a few. Interviewers use it to test whether you can read a trace, and then whether you know why the obvious fix is incomplete.

### Question 6. Read the exponent from the operation lengths {#read-exponent}

A device computes $m^d \bmod N$ with left-to-right square-and-multiply. It starts with $r = m$, which uses up the leading 1 bit of $d$, and then for each further bit squares $r$ and multiplies it by $m$ if the bit is 1. A squaring takes 36 cycles and a multiplication 64. One trace shows operations lasting 36, 64, 36, 36, 64, 36, 64 and 36 cycles. What is $d$? How long would square-and-multiply-always take for the same exponent?

> [!SOLUTION] Show solution
>
> 1. Label the operations by length: 36 cycles is a squaring S and 64 cycles a multiplication M, so the trace reads S M S S M S M S ([reading square-and-multiply from one trace](/simple-power-analysis#reading)).
> 2. Every bit after the leading one starts with S. An S followed by M is a 1 bit, and an S followed by another S, or by the end, is a 0 bit. The groups are SM, S, SM, SM and S, so the bits are 1, 0, 1, 1, 0. The cache trace of [Question 25 of the timing and cache questions](/timing-and-cache-attacks-interview-questions#sqmul) comes from a model that starts with $r$ holding one, where the leading bit also shows as S M.
> 3. Put the leading 1 in front: $d = 110110_2 = 54$. Following the exponent of $m$ in $r$ checks it: a squaring doubles it and a multiplication adds one, giving 1, 2, 3, 6, 12, 13, 26, 27 and 54.
> 4. The trace lasts $5 \times 36 + 3 \times 64 = 372$ cycles. Square-and-multiply-always performs one S and one M for each of the 5 bits after the leading one, so it takes $5 \times (36 + 64) = 500$ cycles. For a long random exponent, plain square-and-multiply averages $36 + 64/2 = 68$ cycles per bit against 100, so regularity costs about 1.47 times the time. Figure 1 shows both traces.

![Top: the trace of plain square-and-multiply drawn as eight boxes whose widths are the operation lengths, short boxes of 36 cycles labelled S and long boxes of 64 cycles labelled M, in the order S M S S M S M S. Braces group them into SM, S, SM, SM and S, read as the bits 1, 0, 1, 1, 0 after the leading 1, so d = 110110 in binary, which is 54, in 372 cycles. Bottom: square-and-multiply-always on the same exponent, five identical S M pairs taking 500 cycles, from which no bit can be read.](figures/spa-durations.svg)

*Figure 1. Operation lengths reveal the exponent in plain square-and-multiply; the regular version performs the same pair for every bit.*

### Question 7. What a regular exponentiation still leaks {#regular}

Square-and-multiply-always and the Montgomery ladder both perform one squaring and one multiplication for every exponent bit. What does this regularity cost for a 2048-bit exponent with 1024 one bits? Name an attack that still works against each, and the defence that answers it.

> [!SOLUTION] Show solution
>
> 1. Plain square-and-multiply performs 2047 squarings and 1023 multiplications, since the leading 1 bit costs nothing, 3070 operations in all. A regular algorithm performs $2 \times 2047 = 4094$, about 1.33 times as many ([regular algorithms](/simple-power-analysis#regular)).
> 2. Square-and-multiply-always discards the multiplication of every 0 bit. A fault injected into one multiplication changes the output only if its result was used, so a correct output reveals a 0 bit. Yen, Kim, Lim and Moon described this safe-error attack in 2001 (ICISC); Part XIII returns to it under [safe-error attacks](/fault-attacks-on-rsa-and-ecc#safe-error). The Montgomery ladder uses every result, and Joye and Yen showed in 2002 (CHES) that it resists simple power analysis without dummy operations.
> 3. Both algorithms still compute on values that depend on the key bits. Fouque and Valette's doubling attack (CHES 2003) runs the device on $m$ and on $m^2$. In left-to-right order, the squaring at step $i + 1$ of the run on $m$ squares the same value as the squaring at step $i$ of the run on $m^2$ exactly when bit $i$ is 0, and comparing two traces shows the collision. Yen, Ko, Moon and Ha adapted the idea to the ladder in 2005 (ICISC), where it reveals whether adjacent bits are equal. A chosen input $N - 1$ makes every intermediate value 1 or $N - 1$, and the two look different in a trace ([what a regular sequence still leaks](/simple-power-analysis#data-leaks)).
> 4. Horizontal correlation attacks, from Clavier and co-authors (ICICS 2010), correlate the many word multiplications inside one long-integer multiplication with a model of the operand and recover bits from a single trace.
> 5. The answer to the chosen-input and collision attacks of step 3 is to randomise the operands, by blinding the exponent and the message as in [Question 8](#blinding), while keeping the regular sequence so that one trace still shows no operation pattern. Against the horizontal attacks of step 4, exponent blinding does not help, message blinding stops the correlation version, and implementations also randomise the order of the word products inside each long multiplication. An evaluator runs fixed-versus-fixed tests with two different keys and mounts the collision and chosen-input attacks above ([evaluating an SPA defence](/simple-power-analysis#evaluation)).

### Question 8. How long should the blinding factor be? {#blinding}

A device computes $m^{d'} \bmod N$ with $d' = d + r\,\varphi(N)$ for a fresh random $r$ in every run. With a 32-bit $r$ and a 2048-bit $d$, what does blinding cost? A collision attack in the style of the doubling attack needs one run on $m$ and one run on $m^2$ that happen to use the same $r$. If the attacker collects $T$ runs of each, for which $T$ does she expect one such pair, and what does a 64-bit $r$ change?

> [!SOLUTION] Show solution
>
> 1. For $m$ coprime to $N$, $m^{\varphi(N)} \equiv 1 \pmod N$, so $m^{d + r\varphi(N)} \equiv m^d$ and the result does not change ([randomising the operands](/simple-power-analysis#blinding)).
> 2. $d'$ is about 32 bits longer than $d$, so the exponentiation does about $32/2048 \approx 1.56\%$ more work. A 64-bit $r$ costs about 3.13%.
> 3. Each of the $T \times T$ pairs of runs shares $r$ with probability $2^{-32}$, so the expected number of matching pairs is $T^2/2^{32}$. It reaches 1 at $T = 2^{16} = 65536$ runs of each, which a patient attacker can collect.
> 4. With a 64-bit $r$ the same count needs $T = 2^{32}$, about 4.3 billion runs of each, far beyond a realistic campaign. Coron's 1999 proposal for elliptic curves (CHES) blinded the scalar with a 20-bit random factor; collision arguments like this one are why current designs use 64 bits or more.
> 5. Exponent blinding changes the sequence of operations in every run, so averaging traces and comparing runs both stop working. Message blinding, the base blinding of [Question 8 of the timing and cache questions](/timing-and-cache-attacks-interview-questions#blinding), multiplies $m$ by $u^e$ for a random $u$ and removes the factor $u$ afterwards, which randomises the operands against chosen inputs such as $N - 1$. Neither replaces a regular algorithm: if the sequence still follows the exponent, one trace shows $d'$, which is as good as $d$, so both are combined with a regular one. Exponent blinding does not help against the single-trace horizontal attacks of [Question 7](#regular); message blinding stops the horizontal correlation attack, which needs to know the input, but not attacks that only see two multiplications sharing an operand, so implementations also randomise the order of the word products.

<Quiz id="q3" />

## Difference of means and correlation {#dpa-cpa}

Differential and correlation power analysis are the core of every power-analysis interview. Expect to compute a statistic by hand and to explain why the attack targets the value it does.

### Question 9. Why attack the S-box output? {#why-sbox}

An attacker targets the first round of AES-128, where the key byte $k$ meets the plaintext byte $p$. Why does she predict $\mathrm{HW}(S(p \oplus k))$ rather than $\mathrm{HW}(p \oplus k)$, or the register overwrite $\mathrm{HD}(p, p \oplus k)$?

> [!SOLUTION] Show solution
>
> 1. The overwrite $\mathrm{HD}(p, p \oplus k)$ equals $\mathrm{HW}(k)$ for every plaintext. It does not change from trace to trace, so it cannot correlate with the traces ([where AES leaks](/why-power-leaks#aes-leaks)).
> 2. $\mathrm{HW}(p \oplus g)$ changes with $p$, but guesses close to $k$ predict nearly the same values. In the output of the program in [Question 2](#hw-or-hd), a guess that differs from $k$ in one bit correlates with the correct prediction at 0.75, and the complemented guess $k \oplus \mathtt{0xff}$ at $-1$, so an attack that ranks by $|r|$ cannot separate it from $k$ at all.
> 3. The S-box is highly nonlinear, so a wrong guess predicts values that look unrelated to the true ones. The largest correlation between the correct prediction and the prediction of any wrong guess is 0.2305, and the correct key stands well above every ghost peak ([ghost peaks](/differential-power-analysis#ghosts)).
> 4. For difference of means on one bit the argument is even sharper. Before the S-box every guess predicts either the true bit or its complement, so all guesses give peaks of the same height ([the selection function](/differential-power-analysis#selection)).

### Question 10. Difference of means by hand {#dom}

Six traces have the samples 6, 3, 5, 2, 7 and 1 at one sample index. Guess A predicts the selection bits 1, 0, 1, 0, 1, 0 for them, and guess B predicts 1, 0, 0, 1, 1, 0. Compute the difference of means for each guess. In a full attack every sample has standard deviation 4 across traces, and the device leaks 0.5 units for each 1 bit of the target byte. How many traces does the correct guess need for its peak to stand five noise standard deviations high?

> [!SOLUTION] Show solution
>
> 1. Guess A puts 6, 5 and 7 in group 1, with mean 6, and 3, 2 and 1 in group 0, with mean 2, so $D_A = 6 - 2 = 4$ ([eight traces by hand](/differential-power-analysis#by-hand)).
> 2. Guess B puts 6, 2 and 7 in group 1, with mean 5, and 3, 5 and 1 in group 0, with mean 3, so $D_B = 5 - 3 = 2$. Guess A separates the samples better (Figure 2).
> 3. With a Hamming-weight leak of gain $a$ and uniform values, the selected bit adds $a$ to every trace of group 1 and the other seven bits average out, so the correct guess's $D$ converges to $a = 0.5$ ([the selection function](/differential-power-analysis#selection)).
> 4. With $N/2$ traces in each group, $D$ has the noise standard deviation
>
>    $$
>    \sigma_D = \sqrt{\frac{\sigma^2}{N/2} + \frac{\sigma^2}{N/2}} = \frac{2\sigma}{\sqrt N}.
>    $$
>
>    For $\sigma = 4$ and $N = 1600$ this is 0.2, so the peak is only 2.5 standard deviations high.
> 5. Five standard deviations need $2\sigma/\sqrt N \le 0.5/5 = 0.1$, so $\sqrt N \ge 80$ and $N \ge 6400$ ([how many traces the attack needs](/differential-power-analysis#traces)).

![Two panels with the same six samples 6, 3, 5, 2, 7 and 1 drawn as dots on a vertical scale. Left, guess A: the dots 6, 5 and 7 are filled as group 1 with mean 6, the dots 3, 2 and 1 are hollow as group 0 with mean 2, and an arrow between the two mean lines is labelled D = 4. Right, guess B: group 1 holds 6, 2 and 7 with mean 5, group 0 holds 3, 5 and 1 with mean 3, and the arrow is labelled D = 2.](figures/dom-by-hand.svg)

*Figure 2. The difference of means splits the same samples by each guess's predicted bit; the better guess separates the groups further.*

### Question 11. Pearson's r by hand {#pearson}

Four traces give the predicted Hamming weights 2, 4, 4 and 6 for a key guess, and the measured samples 1, 3, 5 and 7. Compute the sample correlation $r$. Why does correlation power analysis use $r$ instead of the covariance?

> [!SOLUTION] Show solution
>
> 1. Both lists have mean 4. The deviations of the predictions are $-2, 0, 0, 2$ and those of the samples $-3, -1, 1, 3$.
> 2. The sum of products of deviations is $6 + 0 + 0 + 6 = 12$, the sum of squared prediction deviations is 8 and that of the samples is 20.
> 3. Therefore
>
>    $$
>    r = \frac{12}{\sqrt{8 \times 20}} = \frac{12}{\sqrt{160}} \approx 0.949
>    $$
>
>    ([four traces by hand](/correlation-power-analysis#four-traces)).
> 4. The covariance carries the units of the measurement and grows with the gain of the probe and amplifier. The correlation has no units, lies between $-1$ and $+1$, and does not change when the measurement is shifted or scaled by a positive factor, so guesses can be compared on one scale with any setup. Brier, Clavier and Olivier introduced correlation power analysis in 2004 (CHES) ([Pearson's correlation coefficient](/correlation-power-analysis#pearson)).

### Question 12. How large can the correct correlation be? {#rho-theory}

A device leaks $t = \mathrm{HW}(v) + w$, where $v = S(p \oplus k)$ and the noise $w$ has standard deviation 2. What correlation does the correct key approach with the Hamming-weight model, and with a model that predicts one bit of $v$? Now the target byte sits on a 32-bit datapath where three other independent random bytes switch in the same cycle. What happens to the correlation and to the trace count?

> [!SOLUTION] Show solution
>
> 1. The Hamming weight of a uniform byte has variance $8 \times \tfrac14 = 2$, so $\mathrm{SNR} = 2/4 = 0.5$ and $\rho = 1/\sqrt{1 + 1/0.5} = 1/\sqrt 3 \approx 0.577$ ([how strong the correct correlation can be](/correlation-power-analysis#theory)).
> 2. One bit of $v$ correlates with $\mathrm{HW}(v)$ at $1/\sqrt 8 \approx 0.3536$, the last line of the program in [Question 2](#hw-or-hd). The correlation of the one-bit model with the trace is the product $0.577 \times 0.3536 \approx 0.204$, so it needs about 8 times as many traces ([CPA compared with difference of means](/correlation-power-analysis#cpa-vs-dom)).
> 3. The other three bytes add 24 switching bits with variance 6 that the attacker's model does not predict. This algorithmic noise adds to the measurement noise, the same sum as in [Question 3 of the timing and cache questions](/timing-and-cache-attacks-interview-questions#snr), so $\mathrm{SNR} = 2/(6 + 4) = 0.2$ and $\rho = 1/\sqrt{1 + 5} \approx 0.408$.
> 4. The trace count scales as $1/\rho^2$, which goes from 3 to 6, so the wider datapath doubles the attacker's work. Parallel logic is a mild form of hiding for this reason.

<Quiz id="q4" />

## Trace counts, key rank and leakage assessment {#evaluation}

Evaluation questions ask for numbers with a stated confidence. Interviewers listen for whether you know what a number measures as well as whether you can compute it.

### Question 13. How many traces at 99%? {#mangard}

The correct key's correlation is $\rho = 1/\sqrt 5 \approx 0.447$, an SNR of 0.25. Using Mangard's formula, how many traces does the correct key need to beat one uncorrelated wrong key with probability 99%, and with 99.99%? What does the rule of thumb $28/\rho^2$ give? How many traces give 99% against all 255 wrong keys of a byte? Check the answers with a simulated attack.

> [!SOLUTION] Show solution
>
> 1. Mangard's formula (CT-RSA 2004) gives the number of traces for which the correct key, with correlation $\rho$, beats one wrong key of correlation 0 with probability $1 - \alpha$ ([Mangard's trace-count formula](/success-rate-key-rank-and-trace-counts#formula)):
>
>    $$
>    N = 3 + \frac{8\, z_{1-\alpha}^2}{\ln^2 \dfrac{1+\rho}{1-\rho}} .
>    $$
>
> 2. Here $(1 + \rho)/(1 - \rho) \approx 2.618$ and the squared logarithm is about 0.9263. At 99% the one-sided quantile is $z = 2.326$, which gives 49.7, so 50 traces. At 99.99%, $z = 3.719$ gives 122.5, so 123 traces.
> 3. The rule of thumb gives $28/\rho^2 = 140$. It is the formula at 99.99% for a small $\rho$: the logarithm is then close to $2\rho$, so $N \approx 2 z^2/\rho^2$, and $2 \times 3.719^2 \approx 27.7$. At $\rho = 0.447$ that approximation overestimates, giving 140 against the 123 of step 2.
> 4. The 99% of the formula is the probability of beating one wrong key, and a byte has 255 of them. The union bound with $\alpha = 0.01/255$ gives $z = 3.949$ and 138 traces ([which quantile, and against how many keys](/success-rate-key-rank-and-trace-counts#quantile)).
> 5. The program simulates the device of this question and repeats the attack 1000 times at each trace count. It ranks guesses by $r$, since the attacker knows the sign of the leak.
>
>    ```python id="cpa-core"
>    def attack(n):
>        p = rng.integers(0, 256, n)
>        t = HW[S[p ^ KEY]] + rng.normal(0, SIGMA, n)                 # one sample per trace
>        h = H[p] - H[p].mean(axis=0)
>        r = (h * (t - t.mean())[:, None]).sum(0) / np.sqrt((h**2).sum(0) * ((t - t.mean())**2).sum())
>        return r
>
>
>    print(f"sigma = {SIGMA:.3f}, rho in theory = {1 / np.sqrt(1 + SIGMA**2 / 2):.3f}")
>    for n in (50, 138):
>        rs = np.array([attack(n) for _ in range(ATTACKS)])
>        right = rs[:, KEY][:, None]
>        wrong = np.delete(rs, KEY, axis=1)
>        pair = (right > wrong).mean()                                # beats one wrong key
>        first = (right[:, 0] > wrong.max(axis=1)).mean()             # beats all 255
>        print(f"N = {n:3d}: beats one wrong key {pair:.3f}, ranked first {first:.3f}")
>    ```
>
>    ```text id="cpa-out" output-of="cpa_sim"
>    sigma = 2.828, rho in theory = 0.447
>    N =  50: beats one wrong key 0.991, ranked first 0.650
>    N = 138: beats one wrong key 1.000, ranked first 0.992
>    ```
>
> 6. At 50 traces the correct key beats a wrong key in a fraction 0.991 of the comparisons, as the formula predicts, but it ranks first in only 0.650 of the attacks. At 138 traces it ranks first in 0.992 of them, as the union bound promised. A report that quotes "Mangard's formula at 99%" must say which of the two readings it uses.

<details><summary>Full program</summary>

```python id="cpa-full"
# Simulated CPA on one AES key byte: the device leaks HW(S(p XOR k)) plus Gaussian noise.
# Assumptions: gain 1 per bit, noise sigma = 2*sqrt(2) (SNR 0.25), uniform plaintexts,
# guesses ranked by r (the sign of the leak is known). Seed 2026; output is deterministic.
import numpy as np
from aes_sbox import S, HW

SIGMA, KEY, ATTACKS = 2 * np.sqrt(2), 0x2B, 1000
rng = np.random.default_rng(2026)
H = HW[S[np.arange(256)[:, None] ^ np.arange(256)[None, :]]]   # H[p, g] = HW(S(p ^ g))


def attack(n):
    p = rng.integers(0, 256, n)
    t = HW[S[p ^ KEY]] + rng.normal(0, SIGMA, n)                 # one sample per trace
    h = H[p] - H[p].mean(axis=0)
    r = (h * (t - t.mean())[:, None]).sum(0) / np.sqrt((h**2).sum(0) * ((t - t.mean())**2).sum())
    return r


print(f"sigma = {SIGMA:.3f}, rho in theory = {1 / np.sqrt(1 + SIGMA**2 / 2):.3f}")
for n in (50, 138):
    rs = np.array([attack(n) for _ in range(ATTACKS)])
    right = rs[:, KEY][:, None]
    wrong = np.delete(rs, KEY, axis=1)
    pair = (right > wrong).mean()                                # beats one wrong key
    first = (right[:, 0] > wrong.max(axis=1)).mean()             # beats all 255
    print(f"N = {n:3d}: beats one wrong key {pair:.3f}, ranked first {first:.3f}")
```

</details>

### Question 14. Success rate, guessing entropy and the full key {#success-rate}

Ten independent attacks on one key byte rank the true key at positions 1, 1, 2, 1, 4, 1, 1, 3, 1 and 1. Estimate the success rate of order 1 and of order 2, and the guessing entropy. If each of the 16 byte attacks of AES-128 succeeds with probability 0.95, what is the chance that all 16 rank the true byte first? Why do evaluators report the rank of the full key instead?

> [!SOLUTION] Show solution
>
> 1. The success rate of order $o$ is the fraction of attacks that place the true key among the first $o$ candidates, as Standaert, Malkin and Yung defined it (EUROCRYPT 2009). Seven ranks are 1, so the order-1 rate is 0.7, and one more is 2, so the order-2 rate is 0.8 ([success rate](/success-rate-key-rank-and-trace-counts#success-rate)).
> 2. The guessing entropy is the expected rank, estimated by the average $(7 \times 1 + 2 + 4 + 3)/10 = 16/10 = 1.6$ ([guessing entropy](/success-rate-key-rank-and-trace-counts#guessing-entropy)).
> 3. All 16 bytes rank first with probability $0.95^{16} \approx 0.440$.
> 4. That number is too pessimistic, because an attacker who misses a byte at rank 2 simply tries the next candidate. Trying every combination of the top four candidates of each byte costs $4^{16} = 2^{32}$ trial encryptions, about 4.3 billion, which one computer can afford. The rank of the full key, the number of keys that score at least as well as the true key when the byte log-probabilities are added, measures what the attacker faces; rank estimation bounds it when it is too large to count ([the rank of a full key](/success-rate-key-rank-and-trace-counts#full-key-rank)).
> 5. Ten attacks are too few for a precise rate: the standard error of 0.7 estimated from 10 attacks is $\sqrt{0.7 \times 0.3/10} \approx 0.145$. Evaluators repeat hundreds of attacks for each trace count.

### Question 15. Compute a t-value, and count the false alarms {#welch}

In a fixed-versus-random test, 2500 fixed-input traces have mean 20.6 and variance 25 at one sample, and 2500 random-input traces have mean 20.0 and variance 36. Compute Welch's $t$. A device that does not leak is then tested on traces of 100,000 samples with the threshold 4.5. What is the probability of at least one false alarm with one data set, and with the rule that a fail needs the same sample to cross with the same sign in two independent sets?

> [!SOLUTION] Show solution
>
> 1. Welch's statistic is
>
>    $$
>    \begin{aligned}
>    t &= \frac{\bar x_F - \bar x_R}{\sqrt{s_F^2/n_F + s_R^2/n_R}}\\
>    &= \frac{0.6}{\sqrt{0.01 + 0.0144}} \approx 3.84,
>    \end{aligned}
>    $$
>
>    below 4.5, so this sample shows no leak at this number of traces ([fixed versus random at every sample](/leakage-assessment-tvla#fixed-random)).
> 2. For a sample that does not leak and many traces, $t$ is close to standard normal, so $p = \Pr[|t| > 4.5] = 2(1 - \Phi(4.5)) \approx 6.8 \times 10^{-6}$ ([many samples, many chances](/leakage-assessment-tvla#multiple)). Timing tests use the same threshold for the same reason ([Question 13 of the timing and cache questions](/timing-and-cache-attacks-interview-questions#threshold)).
> 3. With one set and 100,000 samples treated as independent, the chance of at least one false alarm is $1 - (1 - p)^{100000} \approx 0.493$, close to a coin flip.
> 4. Goodwill, Jun, Jaffe and Rohatgi's procedure (NIST workshop, 2011) declares a fail only if both sets exceed $+4.5$, or both fall below $-4.5$, at the same sample. For one sample that happens with probability $2(p/2)^2 = p^2/2 \approx 2.3 \times 10^{-11}$, and over the whole trace with about $2.3 \times 10^{-6}$ ([the TVLA procedure](/leakage-assessment-tvla#procedure)). Figure 3 shows the rule.
> 5. Neighbouring samples of a real trace are correlated, so there are fewer independent tests than samples and the one-set figure is an upper bound. The conclusion stands: a single set with the threshold 4.5 is unreliable on long traces.

![Two t-traces, set 1 above and set 2 below, each plotted against the sample index with dashed threshold lines at +4.5 and −4.5. Set 1 has a peak above +4.5 at sample A and set 2 has a peak above +4.5 at sample B, so neither sample fails, since a fail needs the same sample in both sets. Both sets also cross +4.5 at sample C, which is marked as a fail.](figures/tvla-two-sets.svg)

*Figure 3. The two-set rule: a crossing in one set alone is treated as chance, and only a crossing at the same sample with the same sign in both sets counts as a leak.*

### Question 16. What does a TVLA pass prove? {#tvla-meaning}

A vendor reports that its first-order masked AES passed a first-order fixed-versus-random test with ten million traces, and that its unprotected predecessor failed the same test. What does each result show, and what would you ask for next?

> [!SOLUTION] Show solution
>
> 1. The fixed-versus-random test is non-specific: it detects any dependence of the mean trace on the input class, without a key guess or a leakage model. The predecessor's fail shows that its power depends on the data at some sample. It does not show that the key can be extracted, since the dependence may come from loading the plaintext or writing the ciphertext, which an attacker knows anyway ([what a fail and a pass mean](/leakage-assessment-tvla#meaning)).
> 2. The pass shows that this test, with these traces, this setup and this statistic, found no first-order dependence. A first-order masked design is expected to pass it, because masking moves the dependence into how the shares vary together. Ask for second-order tests: univariate on centred squares, where both shares appear at one sample, and bivariate on centred products of sample pairs ([masked implementations and higher orders](/leakage-assessment-tvla#higher-order)).
> 3. Ask how the traces were taken: the bandwidth, the trace count compared with an attacker's budget, and the probe positions, since an electromagnetic probe over the AES block can detect what the supply measurement missed. Ask for specific tests on S-box outputs and for an attack-based evaluation, the success rate and guessing entropy of the strongest profiled attack ([pitfalls in practice](/leakage-assessment-tvla#pitfalls)).
> 4. Standards build on the same test: ISO/IEC 17825 specifies non-invasive test metrics for cryptographic modules, and Whitnall and Oswald analysed its weaknesses (ASIACRYPT 2019). A pass is evidence for a stated effort; it does not prove security ([TVLA in standards and certification](/leakage-assessment-tvla#standards)).

<Quiz id="q5" />

## Templates and machine learning {#profiled}

Profiled attacks assume that the attacker owns a copy of the device. These questions check the statistics behind templates, how classifier results are judged, and which defences still help against such a strong attacker.

### Question 17. Score a template, and count its parameters {#template}

Two one-sample templates share the noise standard deviation 1. The class with Hamming weight 3 has mean 3.0 and the class with weight 4 has mean 4.0. The target trace gives the sample 3.7. By how much does the log-likelihood of weight 4 exceed that of weight 3? An attacker then builds templates for all 256 values of a byte on 10 points of interest. How many parameters must she estimate with one covariance matrix per value, and how many with one pooled matrix?

> [!SOLUTION] Show solution
>
> 1. A Gaussian template gives the log-likelihood $-(x - \mu_c)^2/(2\sigma^2)$ plus a term that is the same for both classes. The difference is
>
>    $$
>    \begin{aligned}
>    &\frac{(3.7 - 3)^2 - (3.7 - 4)^2}{2}\\
>    &= \frac{0.49 - 0.09}{2} = 0.2
>    \end{aligned}
>    $$
>
>    in favour of weight 4 ([a template for one sample](/template-and-profiled-attacks#gaussian)).
> 2. Over several traces, the log-likelihoods of the classes that a key guess predicts add up, and the guess with the largest sum wins ([scoring key guesses](/template-and-profiled-attacks#scoring)).
> 3. Each template has 10 means and a symmetric 10 by 10 covariance matrix with $10 \times 11/2 = 55$ distinct entries. One matrix per value needs $256 \times (10 + 55) = 16640$ parameters; a pooled matrix needs $256 \times 10 + 55 = 2615$ ([building the templates and pooling the covariance](/template-and-profiled-attacks#pooled)).
> 4. A per-value matrix needs well over 10 profiling traces per value to be invertible and stable, while pooling uses all the traces for one estimate. Choudary and Kuhn found the pooled form more efficient (CARDIS 2013). Chari, Rao and Rohatgi introduced template attacks in 2002 (CHES).

### Question 18. Is 28% accuracy good? {#accuracy}

An evaluator trains a neural network on Hamming-weight labels of the S-box output and reports 28% accuracy on attack traces. A second network, trained on the 256 identity labels, reaches 1.5%. Which network is stronger, and how should a profiled machine-learning attack be evaluated?

> [!SOLUTION] Show solution
>
> 1. Hamming-weight labels are imbalanced: weight 4 covers 70 of the 256 values, so a network that always answers 4 scores $70/256 \approx 27.3\%$. An accuracy of 28% may carry almost no information ([accuracy, perceived information and guessing entropy](/machine-learning-profiled-attacks#metrics)).
> 2. For identity labels, chance is $1/256 \approx 0.39\%$, so 1.5% is about four times chance. An attack combines many traces: for each key guess it adds the log-probabilities of the classes that the guess predicts, so a small but consistent advantage accumulates ([from class probabilities to a key ranking](/machine-learning-profiled-attacks#key-ranking)).
> 3. Accuracy decides neither question. The measures that do are the guessing entropy or success rate against the number of attack traces, averaged over many random subsets, and the perceived information. Picek and co-authors showed that accuracy can be extremely deceptive for side-channel evaluation (TCHES 2019).
> 4. A report states the number of profiling traces, the architectures tried and the largest number of attack traces. The open ASCAD database of Benadjila and co-authors (Journal of Cryptographic Engineering, 2020) holds electromagnetic traces of a masked AES on an 8-bit microcontroller, split into 50,000 profiling and 10,000 attack traces of 700 samples each, so results can be compared on the same data.

### Question 19. Defending against an attacker with her own copy {#profiled-defence}

A template attacker owns an identical, freely programmable copy of the target device. Which countermeasures still help against her, which do not, and what does each cost?

> [!SOLUTION] Show solution
>
> 1. She profiles her copy with keys she chooses and then attacks the target with few traces. Chari, Rao and Rohatgi described template attacks as the strongest form of side-channel attack in an information-theoretic sense, given the model ([the attacker and her copy of the device](/template-and-profiled-attacks#threat-model)).
> 2. Re-keying, which limits the traces per key, helps little: with a good SNR a template attack needs very few traces, sometimes one. It costs a key-update protocol and mainly stops non-profiled attacks that need many traces ([what stops template attacks](/template-and-profiled-attacks#defences)).
> 3. Masking with fresh randomness raises the attack order, and the traces needed grow with the order and the noise. It does not stop profiling: Oswald and Mangard applied template attacks to masked AES software (CT-RSA 2007), and neural networks learn the joint leakage of the shares ([masking against classifiers](/machine-learning-profiled-attacks#masking)). The cost is random bits, cycles and area.
> 4. Shuffling and random delays add variation that the templates must model. Convolutional networks trained with shifted copies of traces tolerate jitter, as Cagli, Dumas and Prouff showed (CHES 2017), so hiding gives a constant factor at the cost of time.
> 5. Differences between chips help the defender only by accident. Choudary and Kuhn found that profiling one device and attacking another can substantially reduce a template attack's effectiveness, with DC offsets a significant cause (IEEE TIFS 2018), but an attacker who profiles several devices compensates.
> 6. The evaluation runs profiled attacks with traces from a second device and reports the guessing entropy against the number of attack traces ([defences and how deep-learning attacks are evaluated](/machine-learning-profiled-attacks#evaluation)).

<Quiz id="q6" />

## Electromagnetic analysis {#em}

Electromagnetic questions test the physics of a probe and the reasons a probe can beat a supply measurement.

### Question 20. Raise the probe by 1 mm {#near-field}

A near-field probe sits 0.5 mm above a small current loop on a die, whose radius is much smaller than that height. The probe is raised to 1.5 mm. By what factor do the field amplitude and the signal variance fall? Where does the near field end for a component at 300 MHz, and why does the fall-off make electromagnetic analysis selective?

> [!SOLUTION] Show solution
>
> 1. On the axis of a loop of radius $a$, at a height $z$ much larger than $a$, the field is close to $\mu_0 I a^2/(2 z^3)$ ([from switching current to a magnetic field](/electromagnetic-analysis#fields)). Tripling the height divides the amplitude by $3^3 = 27$ and the variance by $27^2 = 729$.
> 2. The near field ends at about $r_0 = \lambda/(2\pi)$. At 300 MHz the wavelength is $\lambda = c/f = 1$ m, so $r_0 \approx 0.159$ m, and a probe a millimetre above the die is deep in the near field ([near field and far field](/electromagnetic-analysis#near-far)).
> 3. A block twice as far from the probe contributes 8 times less amplitude and 64 times less variance. A probe directly over the AES block hears it loudly and the rest of the chip faintly, while the supply current adds up every block's switching as algorithmic noise. With the same instrument noise the probe therefore reaches a much higher SNR ([why a probe over the right block beats the supply wire](/electromagnetic-analysis#localisation)).
> 4. For a defender this means that a leakage test at one probe position says little. Evaluators scan a grid of positions over the die, map the SNR and test at the hot spots ([finding the hot spot](/electromagnetic-analysis#snr-map)).

### Question 21. Leaks on a radio carrier {#carriers}

A Bluetooth chip transmits on a 2402 MHz channel while its processor, clocked at 64 MHz, runs AES. At which frequencies do the first two pairs of clock-related copies of the leak appear beside the carrier? Why does correlation on raw samples of a carrier with random phase find nothing? What do the screaming-channel results of Camurati and co-authors mean for defenders?

> [!SOLUTION] Show solution
>
> 1. Digital activity mixes with the carrier and produces copies at the carrier plus and minus multiples of the clock: $2402 \pm 64$ gives 2338 and 2466 MHz, and $2402 \pm 128$ gives 2274 and 2530 MHz ([emanations at a distance](/electromagnetic-analysis#far-field)).
> 2. With a random phase, the raw sample averages to zero for every data value, so its correlation with any model is zero. Demodulating first, by mixing with the cosine and sine of the carrier, low-pass filtering and taking the magnitude, recovers the envelope, which carries the data, and CPA on the envelope works ([carriers and demodulation](/electromagnetic-analysis#carriers)). Agrawal, Archambeault, Rao and Rohatgi found several such carriers in near-field signals, each leaking somewhat different information (CHES 2002).
> 3. Camurati, Poeplau, Muench, Hayes and Francillon showed that mixed-signal chips broadcast their digital leakage through their own radio (ACM CCS 2018). They report full key recovery from a software AES at 10 m in an anechoic room with a template attack using 1428 attack traces and 130,000 template traces, each trace the average of 500 measurements of the same encryption.
> 4. Their countermeasures and the costs: no transmission during sensitive computation, which costs latency and scheduling freedom; distance and substrate isolation between the radio and the digital logic, with guard rings or a system-in-package, which cost area and money; masking and hiding as for power. Shielding cannot cover the antenna. An evaluation of such a chip must test at the antenna as well as with near-field probes ([defences and what they cost](/electromagnetic-analysis#defences)).

## Masking in software and hardware {#masking}

Masking is the countermeasure with a security argument, and interviews probe both the argument and the many ways an implementation breaks it.

### Question 22. Why a masked byte has no first-order leak, and how implementations lose that {#boolean}

A byte $v$ is stored as the two shares $v \oplus m$ and $m$, with a fresh uniform mask $m$. Show that the leak $\mathrm{HW}(v \oplus m)$ carries no first-order information about $v$. Then name three implementation mistakes that bring the leak back, and give the cost of the masked S-box table in software AES.

> [!SOLUTION] Show solution
>
> 1. For a fixed $v$, as $m$ runs over all bytes, $v \oplus m$ also runs over every byte exactly once. The mean of $\mathrm{HW}(v \oplus m)$ is therefore 4 for every $v$, and a first-order attack sees the same distribution whatever the secret ([splitting a secret into shares](/masking-in-software#shares)). The part shown below prints the first six lines of the output. The full program under the solution also prints the covariance, the trace ratios for three noise levels and the three-share check, which answer [Question 24](#second-order) and [Question 30](#design).
>
>    ```python id="masking-core"
>    v, m = np.meshgrid(np.arange(256), np.arange(256), indexing="ij")   # v[i, j] = i, m[i, j] = j
>    share = HW[v ^ m]                                                   # leak of the masked share
>    means = share.mean(axis=1)                                          # average over masks, per v
>    print(f"mean HW(v ^ m) over masks: min {means.min():.3f}, max {means.max():.3f}")
>
>    y = (HW[m] - 4) * (share - 4)                 # centred product of the two shares' leaks
>    for w in range(0, 9, 2):
>        print(f"HW(v) = {w}: E[y] = {y[HW[v[:, 0]] == w].mean():+.2f}")
>    ```
>
>    ```text id="masking-out" output-of="masking_q"
>    mean HW(v ^ m) over masks: min 4.000, max 4.000
>    HW(v) = 0: E[y] = +2.00
>    HW(v) = 2: E[y] = +1.00
>    HW(v) = 4: E[y] = +0.00
>    HW(v) = 6: E[y] = -1.00
>    HW(v) = 8: E[y] = -2.00
>    Cov(y, HW(v)) = -1.000
>    sigma = 1: rho1 = 0.816, rho2 = -0.2357, trace ratio = 12.0
>    sigma = 2: rho1 = 0.577, rho2 = -0.1179, trace ratio = 24.0
>    sigma = 3: rho1 = 0.426, rho2 = -0.0643, trace ratio = 44.0
>    three shares: Cov(y3, HW(v)) = +0.500
>    ```
>
> 2. The first mistake is the order of operations. Computing $(p \oplus k) \oplus m_{\text{in}}$ instead of $(p \oplus m_{\text{in}}) \oplus k$ leaves $p \oplus k$ unmasked in a register for one instruction ([masking the S-box with a recomputed table](/masking-in-software#masked-table)).
> 3. The second is a transition between shares. A register that holds $m$ and is overwritten with $v \oplus m$ leaks $\mathrm{HD}(m, v \oplus m) = \mathrm{HW}(v)$ at first order. Balasch and co-authors showed how such transition leakage breaks carelessly written masked software (CARDIS 2014) ([where masked software leaks anyway](/masking-in-software#pitfalls)).
> 4. The third is the table recomputation itself. Tunstall, Whitnall and Oswald showed that computing masked tables will most likely leak the masks unless it is written with care (FSE 2013).
> 5. The masked table $S'(x \oplus m_{\text{in}}) = S(x) \oplus m_{\text{out}}$ must be rebuilt for each new pair of masks: 256 entries, more work than the 160 S-box lookups of one AES-128 encryption, plus 256 bytes of RAM.

<details><summary>Full program</summary>

```python id="masking-full"
# First-order Boolean masking checked over every value v and every mask m (no randomness).
import numpy as np
from aes_sbox import HW

v, m = np.meshgrid(np.arange(256), np.arange(256), indexing="ij")   # v[i, j] = i, m[i, j] = j
share = HW[v ^ m]                                                   # leak of the masked share
means = share.mean(axis=1)                                          # average over masks, per v
print(f"mean HW(v ^ m) over masks: min {means.min():.3f}, max {means.max():.3f}")

y = (HW[m] - 4) * (share - 4)                 # centred product of the two shares' leaks
for w in range(0, 9, 2):
    print(f"HW(v) = {w}: E[y] = {y[HW[v[:, 0]] == w].mean():+.2f}")

cov = np.cov(y.ravel(), HW[v].ravel(), bias=True)[0, 1]
print(f"Cov(y, HW(v)) = {cov:+.3f}")
for sigma in (1, 2, 3):
    rho1 = 1 / np.sqrt(1 + sigma**2 / 2)      # unmasked, first order
    rho2 = cov / (np.sqrt(2) * (2 + sigma**2))  # masked, centred product
    print(f"sigma = {sigma}: rho1 = {rho1:.3f}, rho2 = {rho2:+.4f}, "
          f"trace ratio = {(rho1 / rho2)**2:.1f}")

# Three shares v ^ m1 ^ m2, m1, m2: the centred product of all three leaks, every v, m1, m2.
c3 = 0.0
for m1 in range(256):
    y3 = (HW[m1] - 4) * (HW[m] - 4) * (HW[v ^ m1 ^ m] - 4)
    c3 += (y3 * (HW[v] - 4)).sum()
print(f"three shares: Cov(y3, HW(v)) = {c3 / 256**3:+.3f}")
```

</details>

### Question 23. What higher-order masking costs {#isw-cost}

The ISW AND gadget with $d + 1$ shares computes all $(d+1)^2$ products of shares and uses one fresh random bit for each pair of shares. How many AND operations and random bits does it need at $d = 1, 2, 3$? Rivain and Prouff computed the masked AES S-box with four secure multiplications in the field of 256 elements. How many field multiplications do those secure multiplications cost per AES-128 encryption at $d = 1$ and $d = 2$?

> [!SOLUTION] Show solution
>
> 1. Ishai, Sahai and Wagner's gadget (CRYPTO 2003) needs $(d+1)^2$ AND operations and $d(d+1)/2$ random bits ([a masked AND: the ISW gadget](/masking-in-software#isw)):
>
>    | $d$ | ANDs | Random bits |
>    |---|---|---|
>    | 1 | 4 | 1 |
>    | 2 | 9 | 3 |
>    | 3 | 16 | 6 |
>
> 2. One AES-128 encryption evaluates the S-box $10 \times 16 = 160$ times. Each evaluation uses four secure multiplications of $(d+1)^2$ field multiplications each, so $4 \times 4 \times 160 = 2560$ at $d = 1$ and $4 \times 9 \times 160 = 5760$ at $d = 2$ ([the order and what it costs](/masking-in-software#order)).
> 3. In the field of 256 elements each fresh random value is a whole byte, so the same counts now give random bytes: $4 \times 1 \times 160 = 640$ at $d = 1$ and $4 \times 3 \times 160 = 1920$ at $d = 2$, before any mask refreshing.
> 4. The cost grows quadratically with the order. Rivain and Prouff proved their scheme secure against $d$ probes with $d + 1$ shares (CHES 2010); Coron, Prouff, Rivain and Roche later found that its mask refreshing allowed an attack of lower order and gave a corrected version (FSE 2013). The gain from a higher order appears only with enough noise, which is the next question.

### Question 24. Masking needs noise {#second-order}

An attacker facing a first-order masked byte multiplies the centred leaks of its two shares, each leak being a Hamming weight plus Gaussian noise of standard deviation $\sigma$. Show that the product still depends on $\mathrm{HW}(v)$. By what factor does this second-order CPA need more traces than first-order CPA on the unmasked byte, for $\sigma = 1, 2, 3$? What would you reply to "our AES uses first-order masking, so it is secure"?

> [!SOLUTION] Show solution
>
> 1. Look at one bit position $i$. If $v_i = 0$ the two share bits are equal and the product of their centred values is $+\tfrac14$; if $v_i = 1$ they differ and the product is $-\tfrac14$. Products of different bit positions average to zero, so
>
>    $$
>    \begin{aligned}
>    \mathbb{E}[y \mid v] &= \frac{8 - 2\,\mathrm{HW}(v)}{4}\\
>    &= 2 - \frac{\mathrm{HW}(v)}{2},
>    \end{aligned}
>    $$
>
>    which the program in [Question 22](#boolean) prints as $+2$ down to $-2$ ([second-order attacks and the role of noise](/masking-in-software#second-order)). Messerges introduced second-order attacks on masked software in 2000 (CHES).
> 2. The covariance with $\mathrm{HW}(v)$ is $-\tfrac12 \times 2 = -1$. The two centred leaks are independent, each with variance $2 + \sigma^2$, so
>
>    $$
>    \begin{aligned}
>    \rho_2 &= \frac{-1}{\sqrt 2\,(2 + \sigma^2)},\\
>    \rho_1 &= \frac{1}{\sqrt{1 + \sigma^2/2}} .
>    \end{aligned}
>    $$
>
> 3. The ratio of trace counts is $(\rho_1/\rho_2)^2 = 4(2 + \sigma^2)$, which is 12, 24 and 44 for $\sigma = 1, 2, 3$, as the program prints.
> 4. The reply: first-order masking forces a second-order attack, and that attack's cost grows with the noise. With little noise ($\sigma = 1$) it costs only 12 times the traces of the unmasked design. Chari, Jutla, Rao and Rohatgi showed that with noise the traces needed grow exponentially with the number of shares (CRYPTO 1999), so security comes from the order and the noise together. Ask for the measured noise, second-order leakage tests and the attack-based numbers.

### Question 25. Why software masking fails in hardware, and what fixes it {#glitches}

A designer translates the ISW AND gadget into combinational logic without registers, and the masked AES leaks at first order on silicon. Why? How do threshold implementations and domain-oriented masking fix it, and what do they cost in area, randomness and verification effort?

> [!SOLUTION] Show solution
>
> 1. Signals arrive at different times, and a net switches several times in a cycle before it settles. Before the fresh random bit arrives, a net may briefly compute $a_0 b_0 \oplus a_0 b_1 = a_0 (b_0 \oplus b_1) = a_0 b$, a value that depends on both shares of $b$, and its glitch power leaks $b$. Mangard, Pramstaller and Oswald built an ASIC with masked AES and showed that it leaks because of glitches (CHES 2005) ([how a glitch combines shares](/masking-in-hardware#glitches)).
> 2. Registers stop glitches. If the cross-domain term $a_0 b_1$ is combined with the random bit and stored in a register before it meets anything else, glitches after the register can only combine settled register outputs ([registers stop glitches](/masking-in-hardware#registers)). Figure 4 shows both versions.
> 3. Threshold implementations, from Nikova, Rechberger and Rijmen (ICICS 2006), require correctness, non-completeness (each output function omits at least one share of every input) and uniformity. A function of algebraic degree $t$ needs at least $td + 1$ input shares for order $d$, as Bilgin and co-authors showed (ASIACRYPT 2014), so an AND, of degree 2, needs 3 shares at first order ([threshold implementations](/masking-in-hardware#ti)).
> 4. Domain-oriented masking, from Gross, Mangard and Korak (2016), uses $d + 1$ shares and $d(d+1)/2$ fresh random bits per AND, and registers each cross-domain term ([domain-oriented masking](/masking-in-hardware#dom)).
> 5. Reported costs: a compact unprotected AES-128 takes 2400 GE and 226 cycles, and its threshold implementation 11031 GE and 266 cycles, about 4.6 times the area (Moradi and co-authors, EUROCRYPT 2011). A first-order domain-oriented AES takes 6 kGE, 246 cycles and 18 random bits per S-box operation (Gross, Mangard and Korak, CT-RSA 2017), about 2.5 times the compact design. The designs use different libraries, so the ratios are indicative.
> 6. Verification works in the robust probing model, where a probe also sees glitches and transitions (Faust and co-authors, TCHES 2018). Tools such as maskVerif, SILVER and PROLEAD check netlists against it, and leakage tests on silicon follow ([verifying a masked design](/masking-in-hardware#verification)).

![Left, unregistered: shares a0, b0 and b1 feed two AND gates whose outputs meet in an XOR before the random bit z arrives, so a glitch on the net q0 briefly carries a0 times b, which depends on both shares of b. Right, domain-oriented: the cross-domain product a0 b1 is XORed with z and stored in a register, and only then XORed with the in-domain product a0 b0, so a glitch on q0 sees a0, b0 and the register output and never both shares of b.](figures/glitch-dom.svg)

*Figure 4. A glitch can combine two shares of one variable when the logic has no register; domain-oriented masking registers the cross-domain term after adding fresh randomness.*

<Quiz id="q7" />

## Hiding {#hiding}

Hiding countermeasures lower the signal-to-noise ratio and leave the dependence on the data in place. Interviewers want the factor each one buys, the attacker's answer to it, and its cost.

### Question 26. Shuffle 16 S-boxes {#shuffling}

Unprotected, the correct key reaches correlation $\rho$ at the S-box sample. The implementation now processes its 16 S-boxes in a random order. By what factor does the trace count grow for an attacker who watches one fixed sample, and for one who adds up the 16 samples where the target byte might be? Compare a random delay that puts the target at one of 10 positions, and give the cost of shuffling.

> [!SOLUTION] Show solution
>
> 1. The fixed sample handles the target byte in one encryption out of 16. The covariance falls by 16 while the variance of the sample stays the same, so the correlation becomes $\rho/16$ and the traces grow by $16^2 = 256$ ([shuffling](/hiding-countermeasures#shuffling)).
> 2. The sum of the 16 samples keeps the full covariance but carries 16 times the variance, so the correlation becomes $\rho/\sqrt{16} = \rho/4$ and the factor is 16 (Figure 5).
> 3. A random delay over 10 positions costs the attacker a factor of 100 at one sample and 10 with integration, and alignment can remove most of it ([random delays](/hiding-countermeasures#random-delays)).
> 4. Veyrat-Charvillon, Medwed, Kerckhof and Standaert report an AES on an 8-bit AVR microcontroller at 2739 cycles unprotected and 6934 cycles with randomized-path shuffling, about 2.53 times (ASIACRYPT 2012). The permutation must be fresh for every encryption, and it can leak itself: a random start index is easy to enumerate. They call shuffling a noise amplifier, which needs noise to amplify.
> 5. Combined with masking the factors multiply, which is why protected products use both ([hiding and masking](/hiding-countermeasures#hiding-vs-masking)).

![A grid of four encryptions, one per row, each with 16 slots for the S-box operations; the slot holding the target byte is shaded and falls in a different column in every row. An outlined column, labelled watched slot, holds the target in only some rows; the caption under the grid reads watch one slot, correlation rho over 16, 256 times the traces. A bracket under all 16 columns goes with the line sum all 16 slots, correlation rho over 4, 16 times the traces.](figures/shuffle.svg)

*Figure 5. Shuffling moves the target byte to a random slot; watching one slot divides the correlation by 16, and summing all slots divides it by 4.*

### Question 27. Noise generators and dual-rail logic {#dual-rail}

A device leaks $\mathrm{HW}(v)$ with measurement noise of variance 4. A noise generator adds independent noise of variance 12. By what factor does the trace count grow? Then explain how wave dynamic differential logic (WDDL) hides the leak, what it costs and where it still leaks.

> [!SOLUTION] Show solution
>
> 1. The SNR falls from $2/4 = 0.5$ to $2/16 = 0.125$, and $\rho^2 = 1/(1 + 1/\mathrm{SNR})$ falls from $1/3$ to $1/9$, so the attacker needs 3 times as many traces ([adding noise](/hiding-countermeasures#noise)). The generator costs power and area for a constant factor.
> 2. WDDL, from Tiri and Verbauwhede (DATE 2004), carries every signal on two rails, the value and its complement. In the precharge phase both rails are 0; in the evaluation phase exactly one rises. Every signal switches exactly one rail in every cycle, whatever the data. The logic uses only AND and OR, and inversion swaps the two rails ([dual-rail precharge logic](/hiding-countermeasures#dual-rail)).
> 3. They report an ASIC area increase of 3.2 to 3.6 times on cipher datapaths, half the data rate, and 3.5 times the energy per cycle in a test circuit.
> 4. The balance depends on the two rails having equal capacitance, which routing rarely gives exactly. Even with matched rails, a logic gate evaluates as soon as one input decides its output, so the evaluation time depends on the data; Suzuki and Saeki showed this early propagation leak (CHES 2006). Masked dual-rail logic, from Popp and Mangard (CHES 2005), removes the routing constraint but still suffered from early propagation on a prototype chip ([where dual-rail logic leaks](/hiding-countermeasures#dual-rail-limits)).
> 5. The evaluation is a leakage test on the manufactured chip, including localised electromagnetic probes, since the two rails of a signal run in different places on the die.

## Power channels without a probe {#no-probe}

The last chapter of the part moved the probe inside the chip. Interviewers ask about these channels because they reach cloud machines and shared FPGAs.

### Question 28. Read an energy counter that wrapped {#rapl}

A processor's package energy counter is 32 bits wide and counts in units of $2^{-16}$ J. A program reads 4,294,960,000 and, 1 ms later, 1,000. How much energy did the package use, and at what average power? How long does the counter take to wrap at that power? Which defences closed the PLATYPUS attacks, and what did they cost?

> [!SOLUTION] Show solution
>
> 1. The counter wrapped, so the difference is $2^{32} - 4294960000 + 1000 = 7296 + 1000 = 8296$ counts ([energy counters](/software-visible-power-channels#energy-counters)).
> 2. The energy is $8296 \times 2^{-16}$ J $\approx 126.59$ mJ, an average of about 126.6 W over the millisecond. The unit $2^{-16}$ J is about 15.3 µJ, the default that Intel documents for its energy counters.
> 3. The full range is $2^{32} \times 2^{-16} = 65536$ J, so at this power the counter wraps after about 518 s, and software must read it more often than that.
> 4. Lipp and co-authors' PLATYPUS attacks (IEEE S&P 2021) used the fact that ordinary programs could read the counter, whose energy depends on the Hamming weight of processed data. They report breaking kernel address randomisation, a covert channel, and AES-NI key recovery from the kernel with 4 million traces in 50 hours, where 15 of the 16 key bytes came out directly ([PLATYPUS](/software-visible-power-channels#platypus)).
> 5. A Linux change in November 2020 made the energy files readable only by root, which stops the unprivileged attacker and costs monitoring tools their unprivileged access. Intel's microcode update filters the reported energy, computing it from activity counters with added noise, and turns filtering on automatically when SGX is enabled; the cost is accuracy, which Intel gives as a difference of 0 to 50% at 1 ms intervals for the first version of the filter ([defences and what they cost](/software-visible-power-channels#defences)).
> 6. Collide+Power, from Kogler and co-authors (USENIX Security 2023), leaks data where the attacker's and the victim's values meet in a shared structure. Constant-time code does not help, because the leak is in the data values themselves, as with the power-limited frequency of [Question 29 of the timing and cache questions](/timing-and-cache-attacks-interview-questions#frequency).

### Question 29. A ring oscillator as a voltmeter {#fpga}

A tenant on a shared FPGA builds a ring oscillator running at 600 MHz and counts its edges for 1000 cycles of a 100 MHz reference clock. A neighbour's activity lowers the oscillator's frequency by 0.4%. By how many counts does the reading fall? Why does rejecting designs with combinational loops not end such attacks, and what other defences exist?

> [!SOLUTION] Show solution
>
> 1. The window lasts $1000/(100\ \text{MHz}) = 10$ µs, in which the oscillator completes $600\ \text{MHz} \times 10\ \mu\text{s} = 6000$ cycles. A drop of 0.4% removes 24 counts ([sensors built from logic on a shared FPGA](/software-visible-power-channels#fpga-sensors)).
> 2. When the neighbour's logic switches, the supply voltage sags, logic gates slow down, and the oscillator's frequency falls, so the count measures the neighbour's power. Zhao and Suh built such sensors (IEEE S&P 2018) and report recovering an RSA key from a square-and-multiply module on the same FPGA in 11.4 traces on average without placement constraints.
> 3. A loop ban misses sensors without loops. Schellenberg, Gnad, Moradi and Tahoori built delay-line sensors that measure how far a signal travels in one clock cycle (DATE 2018), and Glamocanin and co-authors used such a sensor against an AES accelerator on a cloud FPGA instance (DATE 2020).
> 4. Other defences: active fences of oscillators between tenants that switch to mask the victim's activity (Krautter and co-authors, ICCAD 2019), which cost area and power; physical separation of tenants, which costs utilisation; and masking or hiding in the victim design, as for an external probe ([defences and what they cost](/software-visible-power-channels#defences)).

<Quiz id="q8" />

## A whiteboard question {#whiteboard}

A design question closes most interviews. It has no single right answer: the interviewer wants a plan with numbers, stated assumptions and an evaluation.

### Question 30. Protect an AES coprocessor against a million traces {#design}

You design the AES-128 coprocessor of a microcontroller. The threat is a physical attacker with a probe who can collect one million traces per key and may own a copy of the chip. On the unprotected prototype the S-box register leaks the Hamming weight of the S-box output plus noise of standard deviation 4 in the same units. Propose countermeasures, estimate with the formulas of this part how many traces each version needs, and say how you would evaluate the result.

> [!SOLUTION] Show solution
>
> 1. Baseline: $\mathrm{SNR} = 2/16$, so $\rho_1 = 1/3$, and Mangard's formula at 99% against one wrong key gives 94 traces, as in [Question 4](#averaging). The budget of one million traces is about 10,600 times that, so the countermeasures must multiply the attacker's work by at least this factor.
> 2. First-order domain-oriented masking forces a second-order attack. With $\sigma = 4$, $\rho_2 = 1/(\sqrt 2 \times 18) \approx 0.0393$, and the formula gives 7010 traces, about $4(2 + \sigma^2) = 72$ times the baseline ([Question 24](#second-order)).
> 3. Shuffling the 16 masked S-box operations, with the masks at fixed positions, lets the attacker at best sum 16 candidate samples, which divides the correlation by 4: 112,217 traces. That is still below the budget.
> 4. Second-order masking with three shares forces a third-order attack on the centred product of three leaks. Per bit, the product averages $-\tfrac18$ when $v_i = 0$ and $+\tfrac18$ when $v_i = 1$, so $\mathbb{E}[y \mid v] = \mathrm{HW}(v)/4 - 1$ and the covariance with $\mathrm{HW}(v)$ is $+0.5$, the last line of the program in [Question 22](#boolean). The product has variance $(2 + \sigma^2)^3$, so
>
>    $$
>    \rho_3 = \frac{1}{2\sqrt 2\,(2 + \sigma^2)^{3/2}} \approx 0.00463,
>    $$
>
>    and the formula gives 504,991 traces. Each extra share multiplies the count by $4(2 + \sigma^2) = 72$ in this model. With shuffling the count reaches about 8.08 million, a margin of about 8 over the budget.
> 5. Cost: domain-oriented masking needs $d(d+1)/2$ random bits per AND, 3 instead of 1. If the first-order design's 18 random bits per S-box scale the same way, the second-order S-box needs about 54, which a fast random number generator must supply. Area grows roughly quadratically with the number of shares, and shuffling adds a fresh permutation per encryption.
> 6. Evaluation: verify the netlist in the robust probing model with glitches and transitions; run leakage tests on silicon at first and second order, univariate and bivariate, with more traces than the attacker's budget; mount profiled attacks with traces from a second chip and report the guessing entropy against the trace count; scan the die with an electromagnetic probe; and measure the real noise, since every estimate above depends on $\sigma$. The random number generator needs health tests and an alarm, because a stuck generator gives constant masks and the design then leaks at first order.
> 7. Where the estimate breaks: it assumes Gaussian noise, a Hamming-weight model and shares that leak independently. A profiled attacker with a better model gains a constant factor, and coupling or transitions between shares can lower the effective order, which is why the margin matters. The 99% is also against one wrong key, as [Question 13](#mangard) showed.

## From watching to acting {#next}

Every question here assumed an attacker who only watches. The next part of the course lets the attacker act: by shortening a clock cycle, lowering the supply voltage or firing a pulse at the chip, she makes it compute a wrong result and learns the key from the error. It begins with [why faults happen](/why-faults-happen-timing-violations), and the dummy multiplication of [Question 7](#regular) returns there as a target of [safe-error attacks](/fault-attacks-on-rsa-and-ecc#safe-error), since a fault reveals whether its result was used.
