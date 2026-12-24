---
title: "Timing and Cache Side Channels in Interview Questions"
slug: "timing-and-cache-attacks-interview-questions"
date: "2026-12-24"
updated: "2026-12-24"
description: "Thirty interview questions on side channels, timing attacks, constant-time code, leakage tests, cache attacks from Prime+Probe to eviction sets, cache defences and the timing channels beyond the cache, each with a worked answer that links to the chapter teaching it."
tags: [hardware-security, interview-questions, side-channels, timing-attacks, constant-time, dudect, cache-attacks, prime-probe, flush-reload, eviction-sets, cache-defences]
series: "hardware-security"
series_order: 85
teaches: [hws-question-bank-timing-and-cache-attacks]
mentions: [hws-side-channel-definition, hws-constant-time-rules, hws-time-driven-cache-attacks, hws-flush-reload, hws-eviction-set, hws-exponentiation-cache-leak]
prerequisites: [system-level-timing-channels]
merged_from: []
---

Interviews for roles in side-channel evaluation, secure cryptographic engineering and processor security return again and again to the material of the last two parts of this course. An interviewer wants to hear that you can describe a leak precisely, estimate how many measurements it takes to exploit, and name the defence that removes it together with its price. This chapter collects thirty such questions, from the definition of a side channel to a whiteboard design for a shared cloud server. Each question comes first and its full answer sits in a box underneath, so you can work it out on paper before you compare. Every answer links to the chapter that teaches the idea in depth.

All numbers are derived step by step. Three short Python programs compute the ones that take more than a line of arithmetic, and every attack number in them comes from a simulation or a formula with stated assumptions; published results are credited to the papers that reported them. The questions grow harder within each group.

**Prerequisites:** Parts VIII and IX of this series, from [side-channel fundamentals](/side-channel-fundamentals) to [system-level timing channels](/system-level-timing-channels).

## Side channels and how much they leak {#fundamentals}

The first four questions come from [side-channel fundamentals](/side-channel-fundamentals). Interviewers use them to check that you have a model of a leak before you talk about any particular attack.

### Question 1. Side channel or covert channel? {#side-vs-covert}

Define a side channel and a covert channel. Why do researchers who study a new microarchitectural structure often build a covert channel through it before they look for a side-channel attack, and what does the covert channel's bit rate tell them?

> [!SOLUTION] Show solution
>
> 1. A **side channel** is an observable effect of a computation, other than its specified output, that depends on secret data, such as the running time, the supply current or the cache state the computation leaves behind. The victim does not intend to communicate ([what a side channel is](/side-channel-fundamentals#definition)).
> 2. A **covert channel** uses the same kind of medium, but both ends cooperate: a sender (the trojan) deliberately modulates the medium and a receiver (the spy) reads it. It matters wherever a program is confined and must not pass data out, such as a browser plugin or a cloud tenant ([covert and side channels](/side-channel-fundamentals#covert)).
> 3. The trojan chooses the encoding, the symbol length and the timing, while a victim's leak is one unchosen use of the same medium. A victim therefore cannot leak faster than a cooperating trojan could send, so the covert channel's capacity is an upper bound on any side channel through that medium. If even a trojan cannot get bits across, the medium is safe from side channels too.
> 4. The converse does not hold. A fast covert channel shows that the medium carries information, but a side-channel attack still needs victim code whose secret moves the medium.
> 5. For scale, the 1985 Orange Book of the US Department of Defense called a covert channel above 100 bits per second high and one below 1 bit per second acceptable in most environments.

### Question 2. Source, medium and receiver {#parts}

Describe three leaks in terms of their source, medium and receiver: a PIN check that returns at the first wrong digit, timed over a network; T-table AES watched by a Prime+Probe spy on another core; and AES on a smart card measured with an oscilloscope. For each, name a defence that removes one of the three parts.

> [!SOLUTION] Show solution
>
> 1. Every channel has a **source** (the secret-dependent behaviour of the victim), a **medium** (the shared resource or physical quantity it disturbs) and a **receiver** (the attacker's measurement). Removing any one part closes the channel ([what a side channel is](/side-channel-fundamentals#definition)).
> 2. **Early-exit PIN check.** The source is the loop that stops at the first mismatch, the medium is the total response time, and the receiver is the attacker's clock on the other side of the network. A compare that reads every digit and decides once removes the source ([comparing secrets](/constant-time-programming#compare)).
> 3. **T-table AES under Prime+Probe.** The source is the table lookup whose address depends on $p \oplus k$, the medium is the shared last-level cache, and the receiver is the spy timing its own lines. AES instructions or a bitsliced implementation remove the source; [cache partitioning](/defending-caches#way-partitioning) removes the shared medium.
> 4. **AES on a smart card.** The source is the switching activity of the S-box output, the medium is the supply current, and the receiver is the oscilloscope across a shunt resistor. Masking removes the dependence of each intermediate value on the key, and noise generators weaken the medium ([countermeasure families](/side-channel-fundamentals#countermeasures)).
> 5. Figure 1 lines the three cases up. Interviewers like this framing because it turns every defence into the question of which part it removes.

![Three rows, one per leak, each with three boxes from left to right labelled source, medium and receiver, joined by arrows. Row one: early-exit loop, response time, network clock. Row two: secret-indexed table lookup, shared last-level cache, spy timing its own lines. Row three: S-box switching activity, supply current, oscilloscope. Under each row a red note names the defence and the box it removes: constant-time compare removes the source, partitioning removes the medium, masking removes the source.](figures/channel-parts.svg)

*Figure 1. The three parts of a leak, and which part each defence removes.*

### Question 3. Noise that averaging cannot remove {#snr}

An 8-bit intermediate value leaks its Hamming weight on a 32-bit bus. The other 24 bits on the bus carry data that the attacker cannot predict, and electronic noise has a standard deviation of 2, in units of one bit's contribution. What is the signal-to-noise ratio of one sample? The attacker averages 16 runs on the same input. What is the SNR now, and what is the best that averaging can ever give?

> [!SOLUTION] Show solution
>
> 1. The SNR is the variance of the part that depends on the targeted value divided by the variance of everything else ([signal, noise and the SNR](/side-channel-fundamentals#snr)). Each bit of a uniform byte has variance $\tfrac14$, so the signal is
>
>    $$
>    \mathrm{Var}(\mathrm{HW}(v)) = 8 \times \tfrac14 = 2 .
>    $$
>
> 2. The 24 unpredictable bits add switching noise of variance $24 \times \tfrac14 = 6$, and the electronic noise adds $2^2 = 4$, so
>
>    $$
>    \mathrm{SNR} = \frac{2}{6 + 4} = 0.2 ,
>    $$
>
>    which is $-7.0$ dB.
> 3. Averaging 16 runs on the same input divides only the electronic variance by 16. The other 24 bits hold the same data in every run, so their variance stays:
>
>    $$
>    \mathrm{SNR}_{16} = \frac{2}{6 + 4/16} = 0.32 .
>    $$
>
> 4. However many runs are averaged, the switching noise remains, so the SNR can never exceed $2/6 = 0.333$. The attacker gains more by measuring many different inputs, because a statistical attack needs a number of traces roughly proportional to $1/\mathrm{SNR}$, or by locating a sample where fewer other bits switch. The first lines of the program in [Question 4](#capacity) print the three values. Part XII makes that rule exact with Mangard's trace-count formula ([Question 13 of the power-analysis questions](/power-and-em-analysis-interview-questions#mangard)).

### Question 4. Capacity of a timing covert channel {#capacity}

A spy reads a covert channel by timing one probe per symbol: a 0 costs 100 cycles and a 1 costs 130 cycles, with Gaussian noise of standard deviation 10 cycles, and the spy decides at the midpoint. It sends 2000 symbols per second. What error rate, capacity and maximum information rate follow? A colleague suggests averaging four probes per symbol, which halves the noise and cuts the rate to 500 symbols per second. Is that better?

> [!SOLUTION] Show solution
>
> 1. The threshold is $(100 + 130)/2 = 115$ cycles. A symbol is misread when the noise exceeds 15 cycles, which is $15/10 = 1.5$ standard deviations, so the error rate is $p = Q(1.5) = 0.0668$, where $Q$ is the upper tail of the standard normal distribution.
> 2. A binary symmetric channel with error rate $p$ has capacity $C = 1 - H(p)$ bits per symbol, where $H$ is the binary entropy ([the capacity of a noisy channel](/side-channel-fundamentals#capacity)). Here $C = 0.6461$, so the channel carries at most $2000 \times 0.6461 = 1292$ bits per second.
> 3. With four probes averaged, the noise falls to $10/\sqrt{4} = 5$ cycles, the threshold is $15/5 = 3$ standard deviations away and $p = 0.0013$. The capacity rises to 0.9852 bits per symbol, but at 500 symbols per second the channel carries only 493 bits per second.
> 4. The program computes both settings and checks the error rates with a seeded simulation:
>
>    ```python title="noise.py" id="noise-core"
>    # Signal, noise and capacity for Questions 3 and 4 (exact formulas and a seeded check, seed 2026).
>    from math import erfc, log2, sqrt
>    import numpy as np
>
>    def H(p):                                    # binary entropy in bits
>        return 0.0 if p in (0, 1) else -p * log2(p) - (1 - p) * log2(1 - p)
>
>    def Q(z):                                    # upper tail of the standard normal
>        return 0.5 * erfc(z / sqrt(2))
>
>    SIGNAL, OTHER, SIGMA = 2.0, 24 / 4, 2.0      # Var(HW of a byte), 24 other bits, electronic noise
>    for n in (1, 16, 1_000_000):                 # repetitions of the same input, averaged
>        print(f"Q3: average of {n} runs: SNR {SIGNAL / (OTHER + SIGMA ** 2 / n):.3f}")
>
>    rng = np.random.default_rng(2026)
>    for rate, sd in ((2000, 10), (500, 5)):      # one probe per symbol, or the mean of four
>        p = Q(15 / sd)                           # levels 100 and 130 cycles, threshold 115
>        bits = rng.integers(0, 2, 200_000)
>        t = 100 + 30 * bits + rng.normal(0, sd, bits.size)
>        sim = np.mean((t > 115) != bits)
>        print(f"Q4: {rate} symbols/s, sd {sd}: p = {p:.4f} (simulated {sim:.4f}), "
>              f"C = {1 - H(p):.4f} bits/symbol, {rate * (1 - H(p)):.0f} bit/s")
>    ```
>
>    ```text id="noise-out"
>    Q3: average of 1 runs: SNR 0.200
>    Q3: average of 16 runs: SNR 0.320
>    Q3: average of 1000000 runs: SNR 0.333
>    Q4: 2000 symbols/s, sd 10: p = 0.0668 (simulated 0.0667), C = 0.6461 bits/symbol, 1292 bit/s
>    Q4: 500 symbols/s, sd 5: p = 0.0013 (simulated 0.0013), C = 0.9852 bits/symbol, 493 bit/s
>    ```
>
> 5. Averaging is a repetition code, one of the least efficient codes there is. Keeping the fast symbols and adding an error-correcting code can approach the 1292 bits per second of the first setting, while averaging throws away most of the symbols to remove errors that a code would have fixed more cheaply.

<Quiz id="q1" />

## Timing attacks on software {#timing}

The next four questions come from [timing attacks on software](/timing-attacks-on-software). They test whether you can turn a timing difference into a count of measurements and judge a defence by what it costs the attacker and the honest user.

### Question 5. An eight-digit PIN with an early exit {#pin}

A device checks an eight-digit PIN digit by digit and returns at the first wrong digit. It has no retry counter. Noise is large enough that each guess must be timed 50 times before its extra step shows. How many requests does the attack need in the worst case, and how does that compare with guessing blindly? What fixes the device?

> [!SOLUTION] Show solution
>
> 1. The attacker finds the digits one at a time: for each of the first seven digits it times the 10 candidates, 50 times each, and keeps the slowest ([early exits](/timing-attacks-on-software#early-exit)):
>
>    $$
>    7 \times 10 \times 50 = 3500 .
>    $$
>
> 2. The last digit needs no timing, because the device accepts the right PIN, so it adds at most 10 requests. The worst case is $3500 + 10 = 3510$ requests.
> 3. Blind guessing needs up to $10^8$ requests, so the leak turns an exponential search into a linear one: about $10n$ timed candidates for $n$ digits instead of $10^n$.
> 4. Two fixes belong together. A compare that reads every digit, combines the differences and decides once removes the leak ([comparing secrets](/constant-time-programming#compare)). A retry counter that locks the device after a few wrong PINs stops the timing attack and blind guessing alike, because both need many attempts.

### Question 6. Why the right guess lowers the variance {#kocher}

In Kocher's attack on square-and-multiply, the attacker knows the first 10 bits of a 64-iteration exponentiation and tests bit 11. Each iteration's time has variance 20 cycles squared and everything else has variance 400. What residual variance does each guess leave, and why? With independent normal iteration times, how many measured messages give the right guess with probability 0.95?

> [!SOLUTION] Show solution
>
> 1. The measured time is $T = e + \sum_i t_i$, where $e$ is everything outside the 64 iterations (variance 400) and $t_i$ is the time of iteration $i$. For a guessed prefix the attacker emulates the first iterations of every message and subtracts their predicted times. Each correctly emulated iteration removes one $\mathrm{Var}(t)$, while each wrongly emulated one leaves the real term in place and adds an unrelated fake one, so it adds $\mathrm{Var}(t)$ ([Kocher's variance test](/timing-attacks-on-software#kocher)).
> 2. Testing bit 11 means emulating 11 iterations. Under the right guess $64 - 11 = 53$ iterations remain:
>
>    $$
>    400 + 53 \times 20 = 1460 .
>    $$
>
> 3. Under the wrong guess the first 10 iterations are right and the eleventh is wrong, so it counts twice:
>
>    $$
>    400 + (53 + 2) \times 20 = 1500 .
>    $$
>
>    The gap is $2\,\mathrm{Var}(t) = 40$ cycles squared.
> 4. With $j$ messages, Kocher's estimate says the right guess wins with probability about $\Phi\bigl(\sqrt{j(b - c)/(2(w - b))}\bigr)$, where $w = 64$ is the number of iterations, $b = 11$ the number the attacker emulates and $c = 10$ the number a wrong guess still gets right, so the numerator counts the wrongly emulated iterations and the denominator the iterations left unknown.
> 5. The estimate assumes that $\mathrm{Var}(e)$ is small. Here $\mathrm{Var}(e) = 400$ is worth $400/20 = 20$ iterations, so $w - b$ becomes $53 + 20 = 73$. Setting the argument to $z_{0.95} = 1.645$ gives
>
>    $$
>    j = 2 \times 73 \times 1.645^2 = 395.1 ,
>    $$
>
>    so about 396 messages. With negligible $\mathrm{Var}(e)$ the formula would give $2 \times 53 \times 1.645^2 = 287$. The count grows in proportion to the variance still unexplained, which is why longer keys and noisier measurements need more messages.

### Question 7. Random delays: the defence and its cost {#delays}

A server's timing leak can be exploited with 10,000 measurements when the network adds noise with a standard deviation of 50 µs. To stop the attack, the server adds a random delay drawn uniformly between 0 and 1 ms to every reply. How many measurements does the attack need now, and what does the defence cost honest clients?

> [!SOLUTION] Show solution
>
> 1. Random delays add noise without removing the signal, and the number of measurements grows with the noise variance ([defences and what they cost](/timing-attacks-on-software#defences)).
> 2. A delay uniform on an interval of width 1000 µs has variance
>
>    $$
>    \frac{1000^2}{12} = 83333 \ \mu\text{s}^2 ,
>    $$
>
>    and the total noise variance becomes $50^2 + 83333 = 85833\ \mu\text{s}^2$.
> 3. The measurement count scales by $85833 / 2500 = 34.3$, so the attack needs about $10000 \times 34.3 = 343000$ measurements, which is more work but still feasible for an automated client.
> 4. Every honest reply waits 500 µs longer on average. The defence therefore slows everyone permanently and only multiplies the attacker's work by a constant. Constant-time code removes the leak itself at a small, fixed cost, which is why random delays appear in interviews as the defence to argue against.

### Question 8. Blinding: the defence and its cost {#blinding}

Explain RSA base blinding. Which timing attacks does it stop, which leaks does it leave, and what does it cost? How does exponent blinding differ?

> [!SOLUTION] Show solution
>
> 1. **Base blinding.** Before decrypting $c$, the server picks a fresh random $r$, computes $c' = c\,r^e \bmod N$, exponentiates to get $c'^d = m\,r$, and multiplies by $r^{-1}$. The exponentiation works on a value the attacker neither knows nor chooses ([blinding](/timing-attacks-on-software#defences)). Part XII calls the same step message blinding ([randomising the operands](/simple-power-analysis#blinding)).
> 2. **What it stops.** Kocher's attack needs the operands of every multiplication, and Schindler's and Brumley and Boneh's attacks need chosen ciphertexts near a factor. All three lose their input, so their predictions become unrelated to the real timings.
> 3. **What it leaves.** The sequence of squarings and multiplications is unchanged, so the Hamming weight of $d$ still shows in the average time, and a single-trace attack that reads the operation sequence, such as a [cache trace of square-and-multiply](/cache-attacks-on-public-key-code#sm-trace), still works.
> 4. **Cost.** With $e = 65537 = 2^{16} + 1$, computing $r^e$ takes 16 squarings and 1 multiplication, plus an inversion for $r^{-1}$. Kocher's cheaper variant keeps a blinding pair and squares both factors before every decryption, 2 squarings in all. Brumley and Boneh quoted a performance penalty of 2% to 10%, depending on the implementation.
> 5. **Exponent blinding** uses $d' = d + k\,\varphi(N)$ for a fresh random $k$, so the bits of the exponent change on every run and the Hamming weight leak disappears too. A 64-bit $k$ lengthens a 2048-bit exponent by $64/2048 = 3.1\%$, and as many extra squarings.

<Quiz id="q2" />

## Constant-time code {#constant-time}

Three questions from [constant-time programming](/constant-time-programming). Interviewers often hand over a few lines of code and ask what is wrong with them.

### Question 9. Find the rule violations {#rules}

A colleague's RSA and AES code contains these four lines, where `kbit`, `key` and `secret` are secret:

```c id="rules-lines"
if (kbit) r = mul(r, x);
y = sbox[key ^ p];
q = secret / 10;
ok = memcmp(tag, mac, 16) == 0;
```

Which rule of constant-time programming does each line break, and how would you rewrite it?

> [!SOLUTION] Show solution
>
> 1. The three rules: no branch on a secret, no memory address that depends on a secret, and no secret operand to an instruction whose latency varies with its operands ([the three rules](/constant-time-programming#rules)).
> 2. `if (kbit) r = mul(r, x);` branches on a key bit. Compute the product always and keep it with a mask, as in square-and-multiply-always, or use a ladder with a branchless swap ([masks and branchless selection](/constant-time-programming#select)).
> 3. `y = sbox[key ^ p];` reads an address that depends on the key, which the cache records. Scan the whole table and keep the wanted entry with a mask, or compute the S-box as logic (bitslicing) or with AES instructions ([table lookups by scanning](/constant-time-programming#lookup)).
> 4. `q = secret / 10;` gives a secret to a division, whose latency depends on its operands on many cores and which Zkt, DIT and DOIT all leave out of their promises. Multiply by a precomputed reciprocal and shift instead.
> 5. `memcmp` returns at the first differing byte in optimised libraries, and its sign tells whether the guess was too small or too large. Use a compare that ORs all byte differences and tests the result once ([comparing secrets](/constant-time-programming#compare)). Its length, 16 here, must be public.

### Question 10. A select without a branch {#select}

Using 32-bit unsigned arithmetic, write the branchless select that returns $a$ when a secret bit $s$ is 1 and $b$ when it is 0, and evaluate it for $a$ = 0x12 and $b$ = 0x34 with both values of $s$. Why must the code use unsigned types, and why does it still need checking after compilation?

> [!SOLUTION] Show solution
>
> 1. Turn the bit into a mask $m = -s \bmod 2^{32}$: all ones (0xffffffff) for $s = 1$ and 0 for $s = 0$. Then
>
>    $$
>    r = b \oplus \bigl(m \wedge (a \oplus b)\bigr)
>    $$
>
>    runs the same three logic instructions for both values of $s$ ([masks and branchless selection](/constant-time-programming#select)).
> 2. Here $a \oplus b$ = 0x26 in both cases. With $s = 1$ the AND keeps 0x26, and $b \oplus$ 0x26 = 0x12, which is $a$. With $s = 0$ the AND gives 0, and $r$ = 0x34, which is $b$.
> 3. Unsigned arithmetic in C wraps modulo $2^{32}$, so $-s$ is well defined. Negating or shifting signed values brings in undefined or implementation-defined behaviour.
> 4. A compiler that can prove $m$ is 0 or all ones may turn the expression back into a branch, which clang does on RV64GC, a target without a conditional move. The binary must be checked, or the mask hidden behind a value barrier, as the next question explains.

### Question 11. The compiler put the branch back: the defence and its cost {#compiler}

A constant-time S-box lookup scans all 256 entries and keeps one with a mask. At `-O2`, gcc turned the loop into a comparison of the counter with the secret index and a single load. Explain why the compiler is allowed to do this, list the defences, and compare the cost of a scanning AES with the alternatives. What do RISC-V Zkt, Arm DIT and Intel DOIT add?

> [!SOLUTION] Show solution
>
> 1. The C standard defines what a program computes and its observable effects; running time is not among them. A compiler may therefore replace a branch-free sequence with a branch, or skip a load whose result it can prove unused, whenever it judges the result faster. gcc noticed that `t[i] & m` is zero whenever `i != idx` and loaded only `t[idx]` ([how compilers break constant-time code](/constant-time-programming#compilers)).
> 2. **Defences.** An empty assembly statement acting as a value barrier hides what the compiler knows about the mask; a `volatile` read does the same at the cost of a memory access; critical routines can be written in assembly; and the shipped binary must be checked at every optimisation level and for every target, with taint tools such as ctgrind and leakage tests such as dudect ([keeping the compiler honest](/constant-time-programming#barriers), [tools](/constant-time-programming#tools)).
> 3. **Cost of scanning.** AES-128 applies the S-box to 16 bytes in each of 10 rounds, 160 lookups per block. Scanning makes each lookup 256 loads:
>
>    $$
>    160 \times 256 = 40960
>    $$
>
>    loads per block instead of 160. Fast constant-time AES therefore uses bitslicing or the processor's AES instructions; scanning suits small tables.
> 4. **Hardware promises.** Zkt, DIT and DOIT state that a listed set of instructions takes data-independent time, which a constant-time program needs for every instruction that touches a secret. They cover listed arithmetic, logic and multiplication instructions. Division is on none of the three lists, and no promise makes a load or store independent of its address or a branch independent of its direction. None of them covers frequency scaling or speculation ([what the hardware promises](/constant-time-programming#hardware)).

<Quiz id="q3" />

## Testing for timing leaks {#testing}

Three questions from [testing for timing leaks](/testing-for-timing-leaks-welch-and-dudect). They separate candidates who can run a tool from those who can say what its output means.

### Question 12. Leak or chance? {#welch}

A fixed-versus-random test of a compare function measures 20,000 calls per class. The fixed class averages 1000.6 cycles and the random class 1000.0, both with a standard deviation of 12 cycles. Compute Welch's $t$ and decide. If the true gap is 0.6 cycles, how likely was this test to detect it, and how many calls per class give 95% power?

> [!SOLUTION] Show solution
>
> 1. Welch's statistic divides the difference of the class means by its standard error ([Welch's t statistic](/testing-for-timing-leaks-welch-and-dudect#welch)):
>
>    $$
>    \begin{aligned}
>    t &= \frac{1000.6 - 1000.0}{\sqrt{12^2/20000 + 12^2/20000}}\\
>      &= \frac{0.6}{0.12} = 5.0 .
>    \end{aligned}
>    $$
>
> 2. $|t| = 5.0$ exceeds the threshold 4.5, so the test reports a leak.
> 3. The effect size is $d = 0.6/12 = 0.05$, and the expected statistic is $d\sqrt{n/2} = 0.05 \times 100 = 5.0$. With $t$ scattered around that value with standard deviation 1, it lands above 4.5 with probability $\Phi(0.5) = 0.691$, so a test of this size misses this leak about three times in ten ([how many measurements a leak needs](/testing-for-timing-leaks-welch-and-dudect#samples)).
> 4. For 95% power the expected statistic must reach $4.5 + 1.645$:
>
>    $$
>    n = 2\left(\frac{4.5 + 1.645}{0.05}\right)^{2} = 30208
>    $$
>
>    calls per class.
> 5. The program repeats the computation and runs one seeded test:
>
>    ```python title="welch.py" id="welch-core"
>    # Welch's t, false alarms and test power for Questions 12 to 14 (seed 2026 for the simulated test).
>    from math import ceil, sqrt
>    from statistics import NormalDist
>    import numpy as np
>
>    Z = NormalDist()                                  # the standard normal distribution
>    DIFF, SD, N, C = 0.6, 12.0, 20_000, 4.5           # gap and noise in cycles, calls per class, threshold
>    t = DIFF / sqrt(SD ** 2 / N + SD ** 2 / N)
>    rng = np.random.default_rng(2026)
>    f, r = rng.normal(1000 + DIFF, SD, N), rng.normal(1000, SD, N)
>    t_sim = (f.mean() - r.mean()) / sqrt(f.var(ddof=1) / N + r.var(ddof=1) / N)
>    d, z95 = DIFF / SD, Z.inv_cdf(0.95)
>    print(f"Q12: t = {t:.2f} (one simulated test: {t_sim:.2f}), effect size d = {d:.3f}")
>    print(f"Q12: chance that |t| > {C} at n = {N}: {1 - Z.cdf(C - d * sqrt(N / 2)):.3f}")
>    print(f"Q12: n per class for 95% power: {ceil(2 * ((C + z95) / d) ** 2)}")
>
>    for c in (1.96, 4.5):
>        p = 2 * (1 - Z.cdf(c))
>        print(f"Q13: P(|t| > {c}) = {p:.2e}; 1000 tests: P(any) = {1 - (1 - p) ** 1000:.4f}")
>
>    n, sd = 2_000_000, 25.0                           # a pass with 2,000,000 calls per class
>    d_min = (C + z95) * sqrt(2 / n)
>    print(f"Q14: smallest d found with 95% power: {d_min:.5f}, {d_min * sd:.3f} cycles")
>    ```
>
>    ```text id="welch-out"
>    Q12: t = 5.00 (one simulated test: 4.88), effect size d = 0.050
>    Q12: chance that |t| > 4.5 at n = 20000: 0.691
>    Q12: n per class for 95% power: 30208
>    Q13: P(|t| > 1.96) = 5.00e-02; 1000 tests: P(any) = 1.0000
>    Q13: P(|t| > 4.5) = 6.80e-06; 1000 tests: P(any) = 0.0068
>    Q14: smallest d found with 95% power: 0.00614, 0.154 cycles
>    ```
>
>    The simulated test gives 4.88, above the threshold as well. About 31% of tests of this size would have stayed below 4.5 and passed the leaky code.

### Question 13. Why the threshold is 4.5 {#threshold}

Why do leakage tests use $|t| > 4.5$ instead of the textbook 1.96? Compute the false-alarm probability of one test at each threshold, and the chance of at least one false alarm when a power trace with 1000 time points is tested point by point. Which other habit of testers inflates false alarms?

> [!SOLUTION] Show solution
>
> 1. Without a leak, $t$ is close to standard normal for large samples, so one test raises a false alarm with probability $2\,Q(c)$: 0.05 at $c = 1.96$ and $6.8 \times 10^{-6}$ at $c = 4.5$ ([the threshold 4.5](/testing-for-timing-leaks-welch-and-dudect#threshold)).
> 2. With $m$ independent tests the chance of at least one false alarm is $1 - (1 - p)^m$. For 1000 time points that is 0.0068 at 4.5 and, to four decimals, 1.0000 at 1.96: the textbook threshold condemns every implementation. [Question 15 of the power-analysis questions](/power-and-em-analysis-interview-questions#welch) repeats the count for longer traces and adds the two-set rule of TVLA.
> 3. Testers also watch the statistic while measurements accumulate and stop when it crosses the threshold. Every look is another chance for a false alarm, so a test checked at 100 looks flags constant-time code far more often than its nominal level.
> 4. A third reason applies to small samples: with few degrees of freedom $t$ has heavier tails than the normal, which is why dudect gives no verdict before it has many thousands of measurements. The second block of the program in [Question 12](#welch) prints the two probabilities.

### Question 14. What a pass proves {#pass}

A constant-time compare passes a dudect-style test after 2,000,000 calls per class, with timing noise of standard deviation 25 cycles. What does the pass prove, and what does it leave open? How would you design the input classes and the measurement order?

> [!SOLUTION] Show solution
>
> 1. A pass means only that this experiment found no evidence of a timing difference between the classes. It bounds the leak by the test's power: the smallest effect detected with 95% power is
>
>    $$
>    \begin{aligned}
>    d &= (4.5 + 1.645)\sqrt{2/2000000}\\
>      &= 0.0061 ,
>    \end{aligned}
>    $$
>
>    about $0.0061 \times 25 = 0.15$ cycles. A smaller leak can pass ([what a pass means](/testing-for-timing-leaks-welch-and-dudect#pass)).
> 2. **Inputs.** Only the classes tried are covered. Use several fixed inputs chosen to hit special cases, such as one equal to the secret where it is known, all zeros and all ones, against fresh random inputs ([two classes of inputs](/testing-for-timing-leaks-welch-and-dudect#classes)).
> 3. **Order.** Choose the class of each call at random and prepare every input before timing starts, so that warm-up, frequency changes and background jobs fall on both classes alike. A blocked order can fail constant-time code ([measurement order](/testing-for-timing-leaks-welch-and-dudect#order)).
> 4. **Scope.** The pass holds for this processor, compiler, build and noise level, and only for the running time. A leak through the cache state left for another program, or through power, does not change the running time and needs its own test, such as the [fixed-versus-random test on power traces](/leakage-assessment-tvla#fixed-random) of Part XII. Static tools check every path but trust a hardware model, so careful projects use both.

<Quiz id="q4" />

## Cache attack classes, Evict+Time and Prime+Probe {#cache-classes}

Three questions from [cache attack classes](/cache-attack-classes) and [Evict+Time and Prime+Probe](/evict-time-and-prime-probe), on T-table AES as the running victim.

### Question 15. Time, trace or access? {#classes}

Classify these attacks as time-driven, trace-driven or access-driven, and say what the attacker observes and where it must stand: Bernstein's 2005 attack on AES timings from a network server; a power trace that shows each table lookup of a smart card as a cache hit or a miss; and a Prime+Probe spy on another core. Where does Evict+Time fit?

> [!SOLUTION] Show solution
>
> 1. **Time-driven** attackers observe one number per run, the total time, which depends only on how many hits and misses occurred. Bernstein's attack is the example. The attacker sends packets to an AES server on another computer and needs no code on the victim's machine, but it first profiles the same software on a machine with the same processor under a known key, and then correlates the two timing profiles. In his experiment the server returned cycle-counter timestamps to keep the noise low; round-trip times measured by the client work with more samples. The signal is weak, and only many millions of encryptions bring it out ([time-driven attacks](/cache-attack-classes#time-driven)).
> 2. **Trace-driven** attackers see the sequence of hits and misses in program order. Software rarely has that view, but a power or electromagnetic trace of a smart card shows each miss, so the attacker needs physical access ([trace-driven attacks](/cache-attack-classes#trace-driven)).
> 3. **Access-driven** attackers learn which cache sets, and so which table lines, the victim used, without their order or count. The Prime+Probe spy runs on the same machine and shares a cache level, here the last-level cache ([access-driven attacks](/cache-attack-classes#access-driven)).
> 4. Evict+Time times the victim's whole run, like a time-driven attack, but the attacker chooses which set each measurement asks about by evicting it first. It sits between the classes: the observation is a time, while the information is about one chosen set ([the classes side by side](/cache-attack-classes#compare)).

### Question 16. How many key bits does the first round give? {#ttable}

T-table AES reads $T_0[p_0 \oplus k_0]$ in the first round, from a line-aligned 1 KiB table of 4-byte entries, with 64-byte cache lines. A noise-free observation shows that the lookup for $p_0$ = 0x9A used line 6. What does the attacker learn about $k_0$? How many key bits can first-round observations give over all 16 bytes, with 64-byte and with 32-byte lines? In practice the attacker sees only which lines stayed untouched. If the other 35 lookups into $T_0$ behave as independent uniform values, about how many encryptions eliminate the 15 wrong candidates for one byte?

> [!SOLUTION] Show solution
>
> 1. A 64-byte line holds 16 entries, so the line of entry $x$ is $\lfloor x/16 \rfloor$, the high nibble of $x$ (Figure 2). Line 6 means the high nibble of $p_0 \oplus k_0$ is 6. The high nibble of $p_0$ is 9, so that of $k_0$ is
>
>    $$
>    9 \oplus 6 = 15 ,
>    $$
>
>    so $k_0$ is one of the 16 values from 0xF0 to 0xFF, and no first-round observation can narrow it further, because the low nibble only chooses an entry inside the line ([what T-table AES gives away](/cache-attack-classes#leak)).
> 2. A table of $1024/B$ lines reveals $\log_2(1024/B)$ bits per key byte: 4 bits with 64-byte lines, 64 of the 128 key bits in all, and 5 bits with 32-byte lines, 80 in all. The rest comes from the second or last round.
> 3. A wrong candidate predicts a line that the first-round lookup did not use. It is eliminated when that line stays untouched by the other 35 lookups, which happens with probability
>
>    $$
>    q = \left(\tfrac{15}{16}\right)^{35} = 0.104 .
>    $$
>
> 4. After $N$ encryptions about $15(1 - q)^N$ wrong candidates remain. This drops below 1 when $N > \ln 15 / (-\ln 0.896) = 24.5$, so about 25 encryptions per byte, and all 16 bytes are attacked at once from the same encryptions ([recovering key nibbles](/evict-time-and-prime-probe#first-round)).

![A column of 16 boxes, numbered 0 to 15, standing for the 16 lines of the 1 KiB table T0; each box holds 16 entries of 4 bytes. Line 6 is highlighted and labelled with its entries 0x60 to 0x6F; on the left, the index x = p0 XOR k0 is split into its high nibble, which selects the line, and its low nibble, which selects the entry inside the line and is invisible to the cache. A note shows p0 = 0x9A and the observed line 6, so the high nibble of k0 is 9 XOR 6 = 15.](figures/ttable-lines.svg)

*Figure 2. A T-table lookup through the cache: the line reveals the high nibble of the index and hides the low nibble.*

### Question 17. Prime+Probe or Evict+Time? {#prime-probe}

Compare Evict+Time and Prime+Probe: what is timed, what the attacker must know and control, and which is stronger. On a 4-way set with LRU replacement, where a hit costs 4 cycles, a miss 246 and reading the timer 30, the victim displaces one of the attacker's four lines. What does the probe of that set cost if the attacker probes in priming order, and in reverse order? Why does the order matter?

> [!SOLUTION] Show solution
>
> 1. **Evict+Time** runs the victim once, evicts one chosen set with the attacker's own congruent lines, runs the victim again with the same input and times the whole run. The attacker must be able to start the victim and time it from start to finish, and must know which sets hold the victim's data ([Evict+Time](/evict-time-and-prime-probe#evict-time)).
> 2. **Prime+Probe** fills sets with the attacker's lines, lets the victim run and times its own lines set by set. It needs no knowledge of the victim's sets in advance, gives a reading for every primed set per victim run, and is unaffected by noise in the victim's own running time, which makes it the stronger tool ([Prime+Probe](/evict-time-and-prime-probe#prime-probe)). Neither needs shared memory or a flush instruction.
> 3. A set the victim left alone probes as 4 hits: $30 + 4 \times 4 = 46$ cycles.
> 4. After the prime, the attacker's oldest line A0 is the one the victim's line replaces. Probing in priming order misses on A0, and its refill evicts A1, the next line probed, which misses and evicts A2, and so on:
>
>    $$
>    30 + 4 \times 246 = 1014 \text{ cycles.}
>    $$
>
> 5. Probing in reverse loads the most recently used lines first, which still hit, and misses only on A0 at the end:
>
>    $$
>    30 + 3 \times 4 + 246 = 288 \text{ cycles.}
>    $$
>
>    Reverse order counts one miss per foreign line, so the probe time measures how many lines the victim brought in, which is the set-occupancy signal.

<Quiz id="q5" />

## Flush+Reload and its variants {#flush-reload}

Three questions from [Flush+Reload](/flush-reload) and [its variants](/flush-reload-variants). Expect follow-ups on what each variant was built to get around.

### Question 18. What Flush+Reload needs {#ingredients}

List the ingredients of a cross-core Flush+Reload attack and explain why each is needed. How does memory deduplication supply the hardest one between virtual machines, and how long does Linux's kernel same-page merging take to scan an 8 GiB guest at its documented default rate of 100 pages every 20 ms?

> [!SOLUTION] Show solution
>
> 1. **A shared physical page** holding the victim's code or constant data, which the attacker can map and read. Caches beyond the first level are physically indexed and tagged, so the attacker's and the victim's virtual addresses name the same cached line ([shared pages](/flush-reload#shared-pages)).
> 2. **A way to remove the line from every cache**, such as `clflush` on x86, so that each round starts from a known state.
> 3. **A cache level that the victim's access fills and the attacker's reload can hit**: across cores, a shared last-level cache, inclusive on the Intel processors where the attack was shown.
> 4. **A fine timer** that tells a reload of a few dozen cycles from one of a few hundred ([what the attack needs](/flush-reload#ingredients)).
> 5. **Deduplication.** The hypervisor merges pages with identical contents into one read-only frame. An attacker that loads a copy of the victim's library into its own memory waits for the merge and then shares the page ([memory deduplication](/flush-reload#dedup)). At 100 pages per 20 ms, the scanner checks
>
>    $$
>    \frac{100}{0.020\ \text{s}} = 5000
>    $$
>
>    pages per second. An 8 GiB guest has $8 \times 2^{30}/4096 = 2097152$ pages of 4 KiB, so one pass takes about 419 s, roughly seven minutes. The defence is to stop sharing pages between trust domains, at the cost of the memory that sharing saved.

### Question 19. Accesses the threshold cannot see {#blind-window}

A Flush+Reload spy divides time into slots of 2000 cycles. Its reload and flush at the end of each slot form a blind window of 250 cycles, in which a victim access is lost. What fraction of single accesses is lost? What if the victim touches the line twice per slot at independent times? What happens with 1000-cycle slots? Name one error that neither a threshold nor a slot length can fix.

> [!SOLUTION] Show solution
>
> 1. An access that falls during the reload is served together with it and looks slow, and one that falls between the reload and the flush is removed before anyone looks (Figure 3). With accesses uniform in the slot, the lost fraction is $w/L$ ([errors a threshold cannot fix](/flush-reload#timing-errors)):
>
>    $$
>    \frac{250}{2000} = 12.5\% .
>    $$
>
> 2. With two accesses per slot, both must fall in the window for the slot to look empty: $0.125^2 = 1.6\%$. Spies therefore watch lines the victim uses often.
> 3. With 1000-cycle slots, one access is lost $250/1000 = 25\%$ of the time and two are lost $0.25^2 = 6.25\%$ of the time. Shorter slots resolve timing more finely but lose more accesses.
> 4. Speculative execution and the prefetcher can load a line the program never uses architecturally, so the spy sees a hit for code that did not run. Yarom and Falkner reduced this by probing lines away from the start of each function.

![A time axis divided into two slots, each ending with a shaded blind window made of the reload and the flush. Victim access A falls early in the first slot and is seen as a fast reload. Victim access B falls inside the shaded window of the second slot and is lost. Labels mark the slot length L and the window length w.](figures/blind-window.svg)

*Figure 3. Flush+Reload slots. An access inside the blind window is lost, whatever the threshold.*

### Question 20. Variants, stealth and detection: the defences and their costs {#variants}

A defender forbids `clflush` in user code, coarsens the timers and deploys a detector that flags processes with many last-level-cache misses. Which variant of Flush+Reload gets past each measure, and what finally stops each variant? Flush+Flush relies on a cached line taking about 12 cycles longer to flush on Sandy Bridge; with Gaussian noise of standard deviation 4 cycles and a threshold in the middle, what is its bit error rate?

> [!SOLUTION] Show solution
>
> 1. **No flush instruction: Evict+Reload.** The attacker evicts the shared line by reading congruent lines of its own, at least $W$ of them for a $W$-way set under LRU. It costs an eviction set and longer rounds, but works wherever the line is shared. Shared pages are the ingredient to remove ([Evict+Reload](/flush-reload-variants#evict-reload)).
> 2. **Miss counters: Flush+Flush.** The spy times the flush itself and never loads the line, so it causes no misses of its own ([Flush+Flush](/flush-reload-variants#flush-flush)). The victim still misses after every flush of a line it uses, so a detector that also counts misses on the victim's side, or system-wide, still sees the attack. Counter-based detection needs thresholds chosen on known programs and misclassifies in both directions ([stealth and detection](/flush-reload-variants#detection)).
> 3. **No fine timer: Prime+Abort.** On processors with Intel TSX, the spy primes a set inside a hardware transaction, and an eviction aborts the transaction, which calls its handler at once without any timer. Disabling TSX stops it; Intel disabled TSX by default on many client processors in 2021, for other reasons ([Prime+Abort](/flush-reload-variants#prime-abort)).
> 4. **Flush+Flush noise.** The midpoint is half the gap, 6 cycles, from each level, so a bit is misread with probability
>
>    $$
>    \Phi\!\left(-\frac{6}{4}\right) = \Phi(-1.5) = 6.7\% .
>    $$
>
>    The two reload levels of Flush+Reload lie hundreds of cycles apart, so Flush+Flush buys its stealth with a much noisier signal.

<Quiz id="q6" />

## Eviction sets, the last-level cache and covert channels {#llc}

Four questions from [eviction sets and LLC attacks](/eviction-sets-and-llc-attacks) and [cache covert channels](/cache-covert-channels). These are the most numerical in an interview, and all of them start from the geometry of the cache.

### Question 21. How many candidate sets? {#llc-geometry}

A 12 MiB last-level cache has 16 ways, 64-byte lines and 6 slices chosen by a hash of the physical address. How many sets does each slice have, and which address bits form the set index? An attacker knows a target line's page offset in a 4 KiB page. Among how many (set, slice) pairs can the line lie, and with what probability is a random line at the same offset congruent with it? What changes with 2 MiB pages?

> [!SOLUTION] Show solution
>
> 1. Each slice holds $12\ \text{MiB}/6 = 2$ MiB, and one set covers $16 \times 64 = 1024$ bytes, so a slice has
>
>    $$
>    \frac{12 \times 2^{20}}{64 \times 16 \times 6} = 2048
>    $$
>
>    sets. The index needs $\log_2 2048 = 11$ bits above the 6 offset bits, so bits 16 to 6 ([why the last-level cache is harder](/eviction-sets-and-llc-attacks#why-llc)).
> 2. A 4 KiB page fixes bits 11 to 0, so 5 index bits (16 to 12) come from the physical frame number, which the operating system chooses. The line can be in $2^5 = 32$ sets of each slice, and the slice hash adds a factor 6: $32 \times 6 = 192$ pairs. A random line at the same offset is congruent with probability $1/192$.
> 3. A 2 MiB page fixes bits 20 to 0 and so the whole set index. Only the slice, which hashes higher bits too, stays unknown, and the probability becomes $1/6$. This is why early LLC attacks used huge pages.
> 4. The first line of the program in [Question 22](#random-set) prints the geometry.

### Question 22. How big must a random eviction set be? {#random-set}

With the cache of Question 21, the attacker collects $N$ random lines at the target's page offset and hopes that at least 16 of them are congruent with the target. How large must $N$ be for the set to evict the target with probability 0.5, and with probability 0.99, for 4 KiB pages and for 2 MiB pages?

> [!SOLUTION] Show solution
>
> 1. Each line is congruent with probability $p$ independently, so the number of congruent lines is binomial and the set evicts the target when it holds at least $W = 16$ of them ([how likely a random set evicts](/eviction-sets-and-llc-attacks#random-sets)):
>
>    $$
>    \begin{aligned}
>    P(N) &= 1 - \sum_{k=0}^{15} \binom{N}{k}\, p^k\\
>         &\qquad \times (1-p)^{N-k} .
>    \end{aligned}
>    $$
>
> 2. The program searches for the smallest $N$ for each goal:
>
>    ```python title="evset.py" id="evset-core"
>    # LLC geometry and random eviction sets for Questions 21 to 23 (exact binomial sums).
>    from math import comb, log2
>
>    LINE, WAYS, SLICES, SIZE = 64, 16, 6, 12 << 20       # 12 MiB, 16 ways, 64-byte lines, 6 slices
>    sets = SIZE // (LINE * WAYS * SLICES)                # sets per slice
>    top = int(log2(LINE)) + int(log2(sets)) - 1          # highest set-index bit
>    hidden = top - 12 + 1                                # index bits above a 4 KiB page offset
>    print(f"{sets} sets per slice, index bits {top}..6, {hidden} above the page offset")
>
>    def p_evict(n, p, w=WAYS):                           # P(at least w of n lines are congruent)
>        return 1 - sum(comb(n, k) * p ** k * (1 - p) ** (n - k) for k in range(w))
>
>    for name, pairs in (("4 KiB pages", 2 ** hidden * SLICES), ("2 MiB pages", SLICES)):
>        p, found = 1 / pairs, {}
>        n = WAYS
>        while 0.99 not in found:
>            for goal in (0.5, 0.99):
>                if goal not in found and p_evict(n, p) >= goal:
>                    found[goal] = n
>            n += 1
>        print(f"{name}: p = 1/{pairs}; P >= 0.5 from {found[0.5]} lines, "
>              f"P >= 0.99 from {found[0.99]} lines")
>        big = found[0.99]
>        print(f"  reducing {big} lines: group testing <= {big * WAYS * (WAYS + 1)} accesses, "
>              f"one at a time about {big * big // 2} accesses")
>    ```
>
>    ```text id="evset-out"
>    2048 sets per slice, index bits 16..6, 5 above the page offset
>    4 KiB pages: p = 1/192; P >= 0.5 from 3008 lines, P >= 0.99 from 5129 lines
>      reducing 5129 lines: group testing <= 1395088 accesses, one at a time about 13153320 accesses
>    2 MiB pages: p = 1/6; P >= 0.5 from 94 lines, P >= 0.99 from 155 lines
>      reducing 155 lines: group testing <= 42160 accesses, one at a time about 12012 accesses
>    ```
>
> 3. With 4 KiB pages, 3008 lines give an even chance and 5129 lines give 0.99. The expected number of congruent lines, $N/192$, is about 16 near $N = 3072$, and the probability climbs steeply around that point.
> 4. With 2 MiB pages the numbers are 94 and 155 lines: huge pages shrink the search about thirty-fold.

### Question 23. Shrinking an eviction set {#reduction}

A pool of 5129 lines evicts the target, but priming and probing 5129 lines is far too slow. Describe how group testing reduces the pool to the 16 congruent lines, bound its cost in memory accesses, and compare it with removing lines one at a time. Does group testing also win for the 155-line pool of 2 MiB pages?

> [!SOLUTION] Show solution
>
> 1. The eviction test answers yes exactly when a group holds at least $W$ congruent lines, a threshold group test. Split the pool into $W + 1$ groups. Any $W$ congruent lines fill at most $W$ groups, so at least one group can be removed and the rest still evicts the target. Test the groups, drop the first one whose removal keeps the eviction, and repeat until $W$ lines remain ([reducing a large eviction set](/eviction-sets-and-llc-attacks#reduction)). Figure 4 runs it on nine lines with $W = 2$.
> 2. A round on $N$ lines runs at most $W + 1$ tests of about $NW/(W + 1)$ lines, about $NW$ accesses, and keeps a fraction $r = W/(W + 1)$ of the lines. Summing the geometric series,
>
>    $$
>    \begin{aligned}
>    T(N) &\le \frac{NW}{1 - r}\\
>    &= NW(W + 1)\\
>    &= 5129 \times 16 \times 17\\
>    &= 1395088 .
>    \end{aligned}
>    $$
>
> 3. Removing one line at a time tests a set of nearly the whole pool for every line, about $N \cdot N/2 = 13153320$ accesses, nearly ten times as many. Group testing is linear in $N$ and quadratic in $W$.
> 4. For 155 lines the bound is $155 \times 16 \times 17 = 42160$ against about $155^2/2 = 12012$, so for small pools the simple method costs no more. Group testing matters when the pool is large, which is the case a defender creates by hiding address bits.

![Four rows show group testing on nine lines A to I for a 2-way set, where lines C and H are congruent with the target. Row one splits the lines into three groups ABC, DEF and GHI; removing DEF keeps C and H, so DEF is dropped. Row two splits ABCGHI into AB, CG and HI and drops AB. Row three splits CGHI into CG, H and I and drops I. Row four splits CGH into C, G and H and drops G, leaving C and H.](figures/group-testing.svg)

*Figure 4. Group testing: every round drops one group that contains no line the eviction depends on.*

<Quiz id="q7" />

### Question 24. Raw rate, capacity and goodput {#goodput}

A cache covert channel uses 2 µs slots, one bit per slot, and suffers a bit error rate of 2%. What are its raw bit rate and its capacity? To deliver data reliably it sends frames of an 8-slot preamble followed by a sequence number of 8 bits, a payload of 64 bits and a CRC of 8 bits, all protected by a Hamming(7,4) code, and resends every frame that fails its CRC, which happens to 10% of transmissions (errors arrive in bursts, so this is a measured rate). What goodput does it reach?

> [!SOLUTION] Show solution
>
> 1. One bit every 2 µs is a raw rate of 500 kbit/s. With $H(0.02) = 0.1414$, the capacity is
>
>    $$
>    500 \times (1 - 0.1414) = 429.3\ \text{kbit/s}
>    $$
>
>    ([raw bit rate, error rate and capacity](/cache-covert-channels#capacity)).
> 2. The coded part holds $8 + 64 + 8 = 80$ bits, 20 codewords of 4 data bits, each sent as 7 bits: 140 slots. With the preamble a frame takes 148 slots and carries 64 payload bits ([frames, codes and resending](/cache-covert-channels#framing)).
> 3. The frame layout alone limits the rate to
>
>    $$
>    500 \times \frac{64}{148} = 216.2\ \text{kbit/s} .
>    $$
>
> 4. Each transmission fails with probability 0.1, so a delivered frame costs $1/(1 - 0.1) = 1.11$ transmissions on average and the goodput is $216.2 \times 0.9 = 194.6$ kbit/s, less than half the capacity. If the 2% flips were independent, Hamming(7,4) would fail on 0.79% of codewords and 14.6% of frames, and the goodput would drop to $216.2 \times 0.8541 = 184.7$ kbit/s. Interviewers ask this to see whether you report goodput or the raw rate. The preamble and sequence number exist because lost slots shift every later bit, an error that a code alone cannot repair ([agreeing on time](/cache-covert-channels#sync)).

## Public-key code and cache defences {#pk-defences}

Three questions from [cache attacks on public-key code](/cache-attacks-on-public-key-code) and [defending caches](/defending-caches).

### Question 25. Reading a square-and-multiply trace {#sqmul}

A Flush+Reload spy watches one line in the squaring routine and one in the multiplication routine of a left-to-right square-and-multiply, and records the operations S M S S M S M S S S M. Which exponent is this? What does square-and-multiply-always cost compared with the original, for this exponent and for a random 1024-bit exponent?

> [!SOLUTION] Show solution
>
> 1. Every bit starts with a squaring, and a multiplication right after it makes that bit 1. So S M reads as 1 and a lone S as 0 ([square-and-multiply on the cache model](/cache-attacks-on-public-key-code#sm-trace)). The cache model starts with $r$ holding one, so the leading bit also shows as S M; the power trace of [Question 6 of the power-analysis questions](/power-and-em-analysis-interview-questions#read-exponent) starts with $r = m$, which uses up the leading bit without an operation.
> 2. The trace splits as S M, S, S M, S M, S, S, S M, which reads 1011001 in binary (Figure 5):
>
>    $$
>    64 + 16 + 8 + 1 = 89 .
>    $$
>
> 3. The trace has 7 squarings and 4 multiplications, 11 operations. Square-and-multiply-always multiplies for every bit and keeps the product only when the bit is 1, so it performs 14 operations, $14/11 = 1.27$ times as many.
> 4. A random 1024-bit exponent with its top bit set has 1024 squarings and on average $1 + 1023/2 = 512.5$ multiplications, about 1.5 operations per bit, against 2 for the always-multiply version and the Montgomery ladder: about 33% more work. The fixed version must also select the result without a branch and without a secret-dependent address, or the cache sees the selection instead ([the defences](/cache-attacks-on-public-key-code#defences)).

![A row of eleven boxes labelled S M S S M S M S S S M, grouped by brackets into S M, S, S M, S M, S, S, S M. Under the groups the bits 1, 0, 1, 1, 0, 0, 1 are written, and at the right the result 1011001 in binary equals 89.](figures/sqmul-trace.svg)

*Figure 5. Reading the exponent from the operation sequence: each squaring starts a bit, and a following multiplication makes it a 1.*

### Question 26. Why a few nonce bits break ECDSA {#nonce}

A cache attack learns only the 2 lowest bits of each ECDSA nonce. Why is that enough to recover the private key, and roughly how many signatures does a 256-bit group need at least? What should the implementation change?

> [!SOLUTION] Show solution
>
> 1. Each signature satisfies $k \equiv s^{-1}h + s^{-1}r\,d \pmod n$ with $h$, $r$ and $s$ public. The key $d$ is the same in every signature, so every leaked fragment of a fresh nonce constrains the same unknown ([from a few nonce bits to the private key](/cache-attacks-on-public-key-code#nonce-bits)).
> 2. A wrong key guess predicts nonces whose 2 low bits match the leaked ones with probability $1/4$, so each signature removes about three quarters of the remaining candidates. Each signature carries at most 2 bits of information about a 256-bit key, so at least $256/2 = 128$ signatures are needed.
> 3. Real groups have far too many keys to test one by one. The signatures instead define a hidden number problem that lattice reduction solves; Nguyen and Shparlinski recovered DSA keys in a 160-bit group in a few minutes from about 100 signatures with 3 known low bits each.
> 4. **Fixes.** A constant-time scalar multiplication (a ladder with branchless swaps, no secret-indexed table reads), a fixed scalar length obtained by adding $n$ or $2n$ to the nonce, and scalar blinding $k' = k + jn$ with a fresh random $j$, which breaks the link between leaked bits of $k'$ and bits of $k$ ([the defences](/cache-attacks-on-public-key-code#defences)).

### Question 27. Partition or randomise? The defences and their costs {#partition}

Four tenants share the cache of Question 21 on a server with 64 GiB of memory. Compare three defences: page colouring, Intel CAT way partitioning, and a randomised cache such as CEASER or MIRAGE. For each, say which attacks it stops, which it leaves open, and what it costs. How many colours does the cache have, and how much memory does each tenant get when the colours are shared equally?

> [!SOLUTION] Show solution
>
> 1. **Page colouring.** The colour bits are the set-index bits above the page offset, so the number of colours is the bytes one way of a slice covers divided by the page size:
>
>    $$
>    \frac{2048 \times 64}{4096} = 32 .
>    $$
>
>    Each tenant gets 8 colours, a quarter of the sets of every slice with all 16 ways, and therefore a quarter of the memory frames, 16 GiB. Colouring stops conflict attacks between tenants, costs memory flexibility, rules out 2 MiB pages and page sharing, and leaves on-core caches with a single colour unprotected ([set partitioning with page colours](/defending-caches#colouring)).
> 2. **Intel CAT.** Each tenant may fill 4 of the 16 ways, so the attacker's lines survive the victim's misses and Prime+Probe sees nothing. Hits are allowed in every way, so Flush+Reload on a shared page still works, and early servers offered only four classes of service. The cost is cache capacity per tenant ([way partitioning](/defending-caches#way-partitioning)).
> 3. **Randomised caches.** A keyed index hides which addresses are congruent, and remapping must finish before an eviction set is found. CEASER's argument assumed a quadratic search; group testing is linear, and Qureshi's own follow-up raised the remap rate from 1% to 35% at a 6% slowdown. MIRAGE removes set conflicts by evicting globally at random, for a reported 2% slowdown and 17% to 20% more storage, and still leaves the cache-occupancy channel ([randomised indexing](/defending-caches#randomised), [MIRAGE](/defending-caches#mirage)).
> 4. The choice depends on the guarantee wanted. Partitioning gives a simple property that can be checked by running the attacks; randomisation keeps the cache shared and cheap, but its guarantee is a race against the best known search ([evaluating a cache defence](/defending-caches#evaluation)).

## Channels beyond the cache {#beyond}

The last questions come from [core timing channels beyond the cache](/beyond-the-cache-core-timing-channels) and [system-level timing channels](/system-level-timing-channels), and end with a design question.

### Question 28. Port contention: the defence and its cost {#ports}

PortSmash read ECDSA nonces from a sibling hardware thread through execution-port contention. Why do cache partitioning and flushing on context switches leave this channel open? Compare the two remaining defences and their costs, using a 16-bit nonce with 9 one-bits under double-and-add and under a ladder.

> [!SOLUTION] Show solution
>
> 1. A port keeps no state: contention exists only while both threads issue work to it in the same cycles. Partitioned or randomised caches, flushing and time protection all act on stored state, so none of them affects it ([what stops port contention](/beyond-the-cache-core-timing-channels#port-defences)).
> 2. **Keep untrusted code off the sibling.** Disabling SMT removes the channel at the cost of the throughput SMT adds. Core scheduling lets only mutually trusting tasks share a core at the same moment and leaves a sibling idle otherwise.
> 3. **Make the instruction sequence independent of the secret.** Double-and-add performs a doubling per bit and an addition per 1 bit, $16 + 9 = 25$ operations for this nonce, and the additions' port usage spells out the bits ([PortSmash](/beyond-the-cache-core-timing-channels#portsmash)). A ladder performs both for every bit, 32 operations, $32/25 = 1.28$ times the work, and about 33% more on average for random nonces.
> 4. Code that only avoids secret-dependent addresses is not enough here: a secret branch whose two sides use different ports still leaks, so the rules of constant-time programming must hold in full.

### Question 29. Constant time, yet the time depends on data {#frequency}

A core's power while computing on 64-bit words of Hamming weight $w$ is $(0.75 + 0.002\,w) f^3$ watts at $f$ GHz, and the power controller holds it at a 60 W limit. Treating the frequency as continuous, how long does a job of $10^9$ cycles take for $w = 0$ and for $w = 64$? Why does constant-time code not help, and what do the two defences cost?

> [!SOLUTION] Show solution
>
> 1. At the limit $f^3 = 60/(0.75 + 0.002\,w)$ ([a model of a power-limited core](/system-level-timing-channels#dvfs-model)). For $w = 0$, $f = 80^{1/3} = 4.309$ GHz; for $w = 64$, $f = (60/0.878)^{1/3} = 4.088$ GHz.
> 2. The job takes
>
>    $$
>    \begin{aligned}
>    \frac{10^9}{4.309 \times 10^9}\ \text{s} &= 232.1\ \text{ms},\\
>    \frac{10^9}{4.088 \times 10^9}\ \text{s} &= 244.6\ \text{ms},
>    \end{aligned}
>    $$
>
>    5.4% longer for the heavier data, although it executes exactly the same cycles.
> 3. Constant-time rules and instruction-timing promises (Zkt, DIT, DOIT) fix the number of cycles. A remote observer measures seconds, which are cycles divided by a frequency that follows power, and power follows the data. Hertzbleed used this against constant-time SIKE implementations from a remote client ([Hertzbleed](/system-level-timing-channels#hertzbleed)). Part XII reads the power more directly, through the [energy counters](/software-visible-power-channels#energy-counters) that software can query.
> 4. **Fix the frequency.** Disabling turbo keeps the core at its base frequency, here taken as 3.0 GHz, so the $w = 0$ job runs $4.309/3.0 = 1.44$ times as long, 44% slower. **Fix the data.** Reject the inputs that drive the secret computation into a low-power state; for SIKE, validating the ciphertext's points cost 5% in Cloudflare's CIRCL and 11% in PQCrypto-SIDH ([fixing the frequency, or the data](/system-level-timing-channels#dvfs-defences)).

<Quiz id="q8" />

### Question 30. Whiteboard: a signing service on a shared cloud host {#whiteboard}

A final design question. A company runs an ECDSA signing service in a virtual machine on a cloud host shared with unknown tenants. The host has SMT, an inclusive last-level cache, memory deduplication and DRAM shared by all. Starting from the threat model, list the timing paths to the signing key, and for each give the cheapest defence, its cost and how you would test that it works.

> [!SOLUTION] Show solution
>
> 1. **Threat model.** The asset is the private key. The attacker is an unprivileged tenant that can run code, time it and share every microarchitectural structure, and a remote client that can request signatures and time them. The hypervisor and hardware are trusted, and physical access is out of scope.
> 2. **The code first.** A constant-time scalar multiplication (a ladder with branchless swaps, no secret-indexed tables, a fixed scalar length) removes the source for every channel at once: total time, caches, ports, predictors, TLBs and DRAM rows. Cost: about a third more group operations than double-and-add, plus engineering effort. Test: read the compiled code for secret branches and addresses, run a taint tool, and run a fixed-versus-random leakage test on the signing time ([constant-time programming](/constant-time-programming), [testing for timing leaks](/testing-for-timing-leaks-welch-and-dudect)).
> 3. **Nonce hygiene.** With scalar blinding, a few leaked bits of the blinded scalar give no bits of the nonce, which is what the lattice attack needs. Cost: a slightly longer scalar.
> 4. **Shared pages.** Ask the provider to disable cross-tenant deduplication, which closes Flush+Reload and its variants. Cost: memory on the host.
> 5. **SMT siblings and the cache.** Dedicated cores or core scheduling close port contention and same-core L1 and TLB channels; LLC partitioning (CAT or colouring) closes cross-core Prime+Probe. Cost: idle hardware threads and cache capacity, which providers usually sell as dedicated instances.
> 6. **Frequency and DRAM.** Constant-time code still leaves frequency scaling; validating inputs and avoiding data-dependent power in long computations is the remedy where turbo cannot be disabled. DRAM row-buffer channels give coarse access patterns that constant-time code already makes key-independent.
> 7. **Evaluation.** Rerun the known attacks against the deployment where possible, as simulated or on a staging host the company owns, and report the leakage test with its measurement count and the smallest effect it could have detected. A pass is evidence at that power, and the evaluation is repeated when the compiler, the library or the host changes ([what a pass means](/testing-for-timing-leaks-welch-and-dudect#pass)).

## From here to transient execution {#next}

These thirty questions cover leaks that come from what a program architecturally does. Part X turns to leaks from work the processor does speculatively and then discards, where the cache attacks of this part become the receiver of a new kind of attack. It begins with [the transient-execution attack model](/transient-execution-attacks-model): [the five steps](/transient-execution-attacks-model#five-steps) of every such attack and [the split between Spectre-type and Meltdown-type attacks](/transient-execution-attacks-model#two-types).
