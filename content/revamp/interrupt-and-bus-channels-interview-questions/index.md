---
title: "Interrupt, Single-Stepping and Bus Channels in Interview Questions"
slug: "interrupt-and-bus-channels-interview-questions"
date: "2026-12-24"
updated: "2026-12-24"
description: "Thirty interview questions on interrupt latency, single-stepping, padding and randomised interrupt defences, the latency lab on PicoRV32, bus contention and the timing countermeasures of small cores, each with a worked answer that links to the chapter teaching it."
tags: [hardware-security, interview-questions, interrupts, interrupt-latency, nemesis, single-stepping, interrupt-padding, bus-contention, busted, data-independent-timing, microcontrollers]
series: "hardware-security"
series_order: 105
teaches: [hws-question-bank-interrupt-and-bus-channels]
mentions: [hws-interrupt-latency-definition, hws-single-stepping, hws-interrupt-padding, hws-lab-latency-measurement-rtl, hws-bus-arbitration-leak, hws-data-independent-timing-mode]
prerequisites: [mcu-timing-countermeasures]
merged_from: []
---

Interviews for embedded security, trusted execution and secure processor design return to the channels of this part because they break designs that look correct on paper. A password check balanced to the cycle, an enclave whose memory nobody else can read, and a secure world with every protection unit configured can all leak to an attacker who owns a timer or a DMA engine. An interviewer wants to see that you can predict what such an attacker measures, cycle by cycle, and that you can name the defence that removes the leak together with its price. This chapter collects thirty such questions, from the definition of interrupt latency to a whiteboard design for a PIN service on a small RISC-V microcontroller. Each question comes first and its full answer sits in a box underneath, so you can work it out on paper before you compare. Every answer links to the chapter that teaches the idea in depth.

The numbers come from small cycle models of the kind this part uses: an in-order core with documented instruction timings, the latency rule measured on PicoRV32 in the lab, and one memory bank shared by two initiators. Three short Python programs compute the answers that take more than a line of arithmetic. Simulated numbers are called simulated, and published results are credited to the papers that reported them. The questions grow harder within each group.

**Prerequisites:** Part XI of this series, from [interrupt latency as a side channel](/interrupt-latency-side-channels) to [timing countermeasures on microcontrollers](/mcu-timing-countermeasures).

## Interrupt latency and Nemesis {#latency}

The first six questions come from [interrupt latency as a side channel](/interrupt-latency-side-channels). Unless a question says otherwise, they use the Ibex timings of that chapter (an ALU instruction takes 1 cycle, a load 2, `mul` 3, a division 37 and a division by zero 2, a branch that falls through 1 and a taken branch 3) and an entry cost of $H = 3$ cycles, which is the model's assumption.

### Question 1. Why the interrupt waits {#boundary}

Why does a processor finish the running instruction before it takes an interrupt, and how does that rule create a side channel? Define interrupt latency precisely, and explain why an attacker compares two latencies instead of reading one as an absolute number.

> [!SOLUTION] Show solution
>
> 1. Interrupts are precise. The processor checks for pending requests only at an instruction boundary, after the current instruction has completed and before the next one is fetched, so the saved state lies exactly between two instructions. On RISC-V, `mepc` receives the address of the first instruction that has not executed, and `mret` returns there as if nothing had happened ([the boundary rule](/interrupt-latency-side-channels#boundary)).
> 2. The side effect is that a request arriving during a long instruction must wait for it. Van Bulck, Piessens and Strackx, who described the Nemesis attack at ACM CCS in 2018, define **interrupt latency** as the number of cycles between the arrival of the request and the execution of the first instruction of the handler.
> 3. The latency has two parts ([the definition](/interrupt-latency-side-channels#definition)):
>
>    $$
>    L = w + H,
>    $$
>
>    where the wait $w$ is the number of cycles the interrupted instruction still needs, counting the cycle of the request, and the entry $H$ is the fixed work of saving the program counter and status, fetching the vector and refilling the pipeline. For an $n$-cycle instruction, $1 \le w \le n$.
> 4. The attacker knows the cycle in which it raised the request and reads a cycle counter as the first instruction of its handler. That reading also contains constant offsets: the counter read itself, any delay before the request reaches the core, and $H$. Two measurements on the same core differ by exactly the difference of their waits, because the constants cancel. Comparing latencies therefore needs no knowledge of $H$.
> 5. Nemesis needs secret-dependent control flow (or a secret operand of a variable-latency instruction), a timer that can fire in a chosen cycle, and a counter that ticks every cycle. It needs no cache, pipeline or speculation, so any core whose multi-cycle instructions run to completion can leak.

### Question 2. Latency inside a long division {#division}

A division with a non-zero divisor occupies cycles 2000 to 2036, and the attacker's timer request arrives in cycle 2010. In which cycle does the first handler instruction execute, and what latency is that? What does an interrupt in cycle 2000 show for a non-zero divisor and for a divisor of zero, and what changes when Ibex's data-independent timing mode is on?

> [!SOLUTION] Show solution
>
> 1. An $n$-cycle instruction that starts in cycle $s$ ends with cycle $s + n - 1$, so a request pending in cycle $a$ waits $w = s + n - a$ cycles:
>
>    $$
>    w = 2000 + 37 - 2010 = 27.
>    $$
>
> 2. The latency is $L = 27 + 3 = 30$ cycles, and the first handler instruction executes in cycle $2010 + 30 = 2040$.
> 3. A request in cycle 2000 meets the first cycle of the division. With a non-zero divisor it waits all 37 cycles, so $L = 40$. A divisor of zero makes the division finish in 2 cycles, so $L = 5$. One interrupt tells whether the divisor was zero, with a margin of $40 - 5 = 35$ cycles, and the margin does not depend on $H$.
> 4. With the data-independent timing (DIT) mode on, Ibex switches off the early completion of a division by zero, so every division takes 37 cycles and both cases give $L = 40$ ([what the mode changes](/mcu-timing-countermeasures#dit-effect)). The instruction class still shows: code that chooses between a division and an addition on a secret leaks through the same measurement.
> 5. The program in the next answer computes the latencies 30 and 5 with the same model.

<Quiz id="q1" />

### Question 3. A branch balanced in cycles {#balanced}

A programmer balances a secret branch on Ibex so that both paths take 4 cycles. Path A runs `lw` (2 cycles), `add` (1) and `add` (1); path B runs `add` (1) and `mul` (3). Counting the first cycle of the paths as offset 0, at which offsets does one interrupt tell the paths apart, and what latencies does the attacker see? State the condition under which two paths look the same to every single interrupt.

> [!SOLUTION] Show solution
>
> 1. A request waits for the next instruction boundary after its offset. The boundaries of a path are the partial sums of its cycle counts: path A ends instructions after cycles 2, 3 and 4, and path B after cycles 1 and 4.
> 2. At offset 0, path A waits 2 cycles for the load and path B 1 cycle for the add, so the latencies are 5 and 4. At offset 1, path A waits 1 cycle (latency 4) while path B has just started the 3-cycle multiply (latency 6). At offset 2 the latencies are 4 and 5, and at offset 3 both paths wait 1 cycle and show 4.
> 3. Offsets 0, 1 and 2 therefore separate the paths, as Figure 1 shows. The program below computes the table with the latency model of the home chapter:
>
>    ```python title="latency.py" id="latency-core"
>    # Questions 2 and 3: the latency model L = w + H on the Ibex timings, with H = 3. Nothing is random.
>    def latency(prog, a, H=3):
>        """IRQ pending in cycle a: wait for the instruction running in cycle a, then H cycles of entry."""
>        end = 0
>        for n in prog:                       # cycle counts; each instruction occupies end .. end + n - 1
>            end += n
>            if a < end:
>                return end - a + H           # the wait w = end - a lies between 1 and n
>
>
>    print("Q2: L =", latency([2000, 37], 2010), "for the division,", latency([2000, 2], 2000), "for a zero divisor")
>    A, B = [2, 1, 1], [1, 3]                 # lw, add, add  |  add, mul: both 4 cycles
>    for a in range(4):
>        print(f"Q3: offset {a}: path A {latency(A, a)}, path B {latency(B, a)}")
>    ```
>
>    ```text id="latency-out"
>    Q2: L = 30 for the division, 5 for a zero divisor
>    Q3: offset 0: path A 5, path B 4
>    Q3: offset 1: path A 4, path B 6
>    Q3: offset 2: path A 4, path B 5
>    Q3: offset 3: path A 4, path B 4
>    ```
>
> 4. Balancing makes the sums of the two paths equal, while one measurement compares where the next boundary lies. Two paths look the same to every single interrupt only when all their boundaries coincide, which means that they execute the same sequence of instruction lengths ([why the balanced loop leaks](/interrupt-latency-side-channels#bsl)).
> 5. With the DIT mode off, as in this group, a secret branch on Ibex cannot meet that condition, because the branch itself takes 3 cycles when taken and 1 when not; even with the mode on, the two arms rarely have the same sequence of instruction lengths. The fix is to remove the branch with a [branchless selection](/constant-time-programming#select), so that both values of the secret run the same instructions.

![Two paths of 4 cycles on a cycle axis with offsets 0 to 3. Path A runs lw in offsets 0 and 1, then add, then add. Path B runs add in offset 0, then mul in offsets 1 to 3. Below, the latency an interrupt sees at each offset with an entry cost of 3: path A 5, 4, 4, 4 and path B 4, 6, 5, 4. Offsets 0, 1 and 2 are shaded because the two latencies differ; offset 3 gives 4 on both.](figures/balanced-branch.svg)

*Figure 1. Both paths take 4 cycles, but their instruction boundaries differ, so an interrupt at offsets 0 to 2 tells them apart.*

<Quiz id="q2" />

### Question 4. The cost of the password attack {#password}

The MSP430 bootstrap loader protects its commands with a 32-byte password, and its comparison loop was balanced with no-ops. Nemesis found that an interrupt in the first cycle after the conditional jump meets a 2-cycle instruction for a wrong byte and a 1-cycle no-op for a right one. The MSP430 needs 6 cycles to accept an interrupt. What latencies does the attacker see, how many enclave calls does a byte-by-byte attack need in the worst case and on average, and how does that compare with guessing the whole password?

> [!SOLUTION] Show solution
>
> 1. The latency is the wait plus the 6 cycles of entry: $2 + 6 = 8$ for a wrong byte and $1 + 6 = 7$ for a right one ([the balanced password check](/interrupt-latency-side-channels#bsl)).
> 2. Every iteration of the loop takes the same number of cycles, so the attacker knows the cycle of the jump for byte $i$. It fills in the bytes it already knows, puts a guess in position $i$, calls the enclave and raises one interrupt. One interrupt per guess decides whether the guess is right.
> 3. In the worst case each byte needs all 256 guesses:
>
>    $$
>    32 \times 256 = 8192 \text{ calls}.
>    $$
>
> 4. If the right value is equally likely to be any of the 256 and the attacker tries them in a fixed order, it needs $(256 + 1)/2 = 128.5$ guesses per byte on average, so $32 \times 128.5 = 4112$ calls.
> 5. A blind search would face $256^{32} = 2^{256}$ passwords, and a stopwatch around the whole call sees the same time for every guess. The interrupt turns an exponential search into a linear one. Texas Instruments later removed the branch, ORing together the XOR of each pair of bytes, which is the [constant-time comparison](/constant-time-programming#compare).

### Question 5. Mean or median on a noisy core {#median}

On SGX, interrupt latencies are noisy. Suppose two instructions differ by 10 cycles, each measurement carries Gaussian noise with a standard deviation of 6 cycles, and in 2% of interrupts an unrelated event adds 300 cycles. An attacker repeats the victim 30 times and compares the mean of the 30 latencies with the midpoint between the two expected values. Roughly how often does the mean mislead, and why does the median of the same 30 values do far better?

> [!SOLUTION] Show solution
>
> 1. Without outliers, the mean of 30 measurements has a standard deviation of $6/\sqrt{30} = 1.10$ cycles. The midpoint lies 5 cycles from each expected value, about 4.6 standard deviations, so the Gaussian noise alone almost never misleads.
> 2. The chance that at least one of the 30 runs contains an outlier is
>
>    $$
>    1 - 0.98^{30} = 0.455.
>    $$
>
> 3. One outlier raises the mean by $300/30 = 10$ cycles. That carries the fast instruction's mean 5 cycles past the midpoint, while it moves the slow instruction's mean further away, which does no harm. Half of the trials use the fast instruction, so the mean misleads in about $0.455/2 \approx 0.23$ of the trials.
> 4. The median does not care how far an outlier lies: one outlier moves it by at most one rank. For Gaussian data the median of $n$ values has a standard deviation of about $1.25\,\sigma/\sqrt{n}$, here 1.37 cycles. The margin of 5 cycles is 3.6 of those, so the median misleads in about 0.0001 of the trials.
> 5. The Nemesis authors cut the noise with the operating system's powers (hyper-threading and frequency scaling switched off, the enclave pinned to its own core) and then took medians over repeated runs ([the SGX results](/interrupt-latency-side-channels#sgx)). The numbers in this answer come from the stated model.

### Question 6. A core that abandons long instructions {#abandon}

A colleague argues that your Cortex-M microcontroller is immune to interrupt-latency attacks, because its core abandons a multi-cycle instruction when an interrupt arrives and executes it again after the handler. Is the argument sound?

> [!SOLUTION] Show solution
>
> 1. For a core that abandons every multi-cycle instruction, such as the Cortex-M0, there is no wait to measure, and the Nemesis authors called it immune to the latency channel. It still leaks through the number of interrupts a run can take, which [instruction counting](/single-stepping-enclaves-and-mcus#counting) exploits.
> 2. Most Cortex-M cores abandon only some instructions. Rodrigues, Bognar, Pinto and Van Bulck (M-Step, USENIX Security 2026) interrupted a Cortex-M33 in every cycle of single instructions and found three classes ([M-Step](/single-stepping-enclaves-and-mcus#m-step)): atomic instructions such as `MOV`, `ADD`, `LDR` and `STR` finish before the interrupt is taken; resumable ones such as multi-register `PUSH` and `POP` stop after the current transfer and continue later; restartable ones such as `LDRD`, `STRD`, multiplies and divides are abandoned and run again.
> 3. Atomic loads leak through latency like the instructions of any simple core. On the authors' board a load delayed the interrupt by 1 cycle from the first SRAM bank, 3 from the second and 2 from flash.
> 4. Through the latency the authors also measured the operand-dependent time of individual divisions, which refuted the claim that Cortex-M cores are immune. The full attack recovered RSA primes from a single trace of key generation in Mbed TLS.
> 5. Abandoning removes the wait of the abandoned instructions only. A defence has to be judged for each instruction class and for each observer, including the one who counts interrupts.

## Single-stepping {#stepping}

The next six questions come from [single-stepping](/single-stepping-enclaves-and-mcus), the attack that interrupts the victim after every instruction and so turns one measurement into a trace of the whole run.

### Question 7. Zero, single and multi-steps {#outcomes}

Define a zero-step, a single-step and a multi-step. Which of the two failures is worse for a stepping attacker? How does SGX-Step recognise zero-steps in a production enclave, and why would an attacker ever cause zero-steps on purpose?

> [!SOLUTION] Show solution
>
> 1. After a **zero-step** no victim instruction has completed, because the interrupt arrived too early, during the resume. After a **single-step** exactly one has completed. After a **multi-step** two or more have, because the interrupt arrived too late ([hitting exactly one instruction](/single-stepping-enclaves-and-mcus#one-instruction)).
> 2. A zero-step costs one more resume. A multi-step loses the measurement of the skipped instruction for that run, so an attacker who must choose aims early.
> 3. A production enclave hides its instruction pointer. The processor sets the accessed bit in the page-table entry of the enclave's code page only when at least one enclave instruction ran after the resume, so SGX-Step clears the bit before each resume, and a bit that is still clear after the interrupt marks a zero-step.
> 4. Causing zero-steps on purpose, **zero-stepping**, holds the victim at one point for as long as the attacker likes. MicroScope (Skarlatos and colleagues, ISCA 2019) replays the transient instructions after a faulting one to collect many samples from one architectural run, and [PLATYPUS](/software-visible-power-channels#platypus) (Lipp and colleagues, IEEE S&P 2021) read a slow software power counter many times for the same enclave instruction ([zero-stepping as a tool](/single-stepping-enclaves-and-mcus#zero-stepping)).
> 5. Zero-stepping and single-stepping need the same control over the timer and differ only in where the interrupt lands, so a defence has to deal with both.

### Question 8. Choosing the timer interval {#window}

In a stepping model, resuming the enclave takes 20 cycles, and the timer interrupt arrives at the programmed interval plus a jitter that is equally likely to be any whole number from −3 to +3 cycles. The victim is a slide of 1-cycle instructions, but the attacker can stretch the first instruction after each resume to 8 cycles with a page-walk assist. Which intervals make every interrupt a single-step? Without the stretch, what is the best the attacker can do?

> [!SOLUTION] Show solution
>
> 1. Count the arrival $t$ from the end of the resume: $t = \text{interval} + j - 20$ for the jitter $j$. An arrival with $t \le 0$ is a zero-step, one inside the first instruction is a single-step, and a later one is a multi-step.
> 2. With the first instruction stretched to 8 cycles, every one of the 7 jitter values must give $1 \le t \le 8$:
>
>    $$
>    \begin{aligned}
>    \text{interval} - 23 &\ge 1,\\
>    \text{interval} - 17 &\le 8.
>    \end{aligned}
>    $$
>
>    The intervals 24 and 25 give only single-steps. An interval of 23 gives a zero-step whenever $j = -3$, one resume in 7, and an interval of 26 gives a multi-step whenever $j = +3$.
> 3. In general a window of $W$ cycles against a jitter of 7 equally likely values leaves $W - 7 + 1$ clean intervals, here 2, and none at all when the window is shorter than the spread of the jitter.
> 4. Without the stretch the window is 1 cycle. Avoiding multi-steps needs $t \le 1$ even for $j = +3$, so the interval can be at most 18, and then only $j = +3$ lands in the window: one resume in 7 gives a step, and the attacker pays 6 zero-steps for each useful step (Figure 2).
> 5. On real hardware Constable and colleagues (USENIX Security 2023) measured an assisted page walk at a mean of 666 cycles against 27 cycles for an ordinary walk, on a timer whose arrival had a standard deviation of 73 cycles. The SGX-Step authors stepped a slide of 100,000 no-ops on a laptop with 102,083 interrupts, of which 2,083 were zero-steps (2.04%) and none multi-steps ([the stepping window](/single-stepping-enclaves-and-mcus#one-instruction)).

![Two timelines in cycles. Top: a resume of 20 cycles, then a first instruction stretched to 8 cycles, then 1-cycle instructions. With an interval of 24 the 7 possible arrival cycles all fall inside the first instruction, so every interrupt is a single-step. Bottom: the same resume followed by a 1-cycle first instruction. With an interval of 18, 6 of the 7 arrival cycles fall before the resume ends and give zero-steps, and 1 falls in the first instruction and gives a single-step.](figures/step-window.svg)

*Figure 2. The single-step window is the length of the first instruction after the resume. Stretched wider than the jitter, it catches every arrival.*

### Question 9. Counting steps to read a key {#count-key}

An enclave loops over the 16 bits of a secret. For a 1 bit it runs a path of 3 instructions and for a 0 bit a path of 5 instructions, and both paths take 7 cycles. An attacker single-steps one call and counts 58 steps in the loop bodies. How many 1 bits does the secret have? What does a stopwatch around the call see, and what must the attacker add to learn the positions of the bits?

> [!SOLUTION] Show solution
>
> 1. Let $x$ be the number of 1 bits. The loop bodies take
>
>    $$
>    3x + 5(16 - x) = 80 - 2x \text{ steps}.
>    $$
>
> 2. Setting $80 - 2x = 58$ gives $x = 11$: the secret has eleven 1 bits.
> 3. The loop bodies take $16 \times 7 = 112$ cycles for every secret, so the stopwatch learns nothing. The leak is the **instruction-counting leak**, which needs no timing difference at all ([counting instructions](/single-stepping-enclaves-and-mcus#counting)).
> 4. To learn the positions, the attacker splits the trace into iterations at a landmark at the loop head, such as its code page or the latency of a fixed instruction. A segment of 3 steps is a 1 bit and one of 5 steps a 0 bit. Moghimi and colleagues (CopyCat, USENIX Security 2020) combined step counts with page-level observations in this way and extracted complete keys from widely used cryptographic libraries in a single run.
> 5. Constant-time interrupt logic does not help here, which is why the Nemesis authors called it necessary but not sufficient. The fix is for both values of the bit to execute the same instructions, for example by computing both results and selecting one without a branch.

<Quiz id="q3" />

### Question 10. Single-stepping leaks nothing by itself {#amplifier}

A reviewer writes that single-stepping is not a side channel at all, since it reveals nothing that the victim computes. In what sense is that right, and why is single-stepping still one of the most damaging tools against enclaves? Name three channels it sharpens and one compiler defence it defeats.

> [!SOLUTION] Show solution
>
> 1. The reviewer is right that stepping measures nothing by itself apart from the number of steps. It decides when the attacker looks ([combining stepping with other channels](/single-stepping-enclaves-and-mcus#combining)).
> 2. It makes every other channel as fine as one instruction. **Latency**: one Nemesis sample per instruction, so two paths with the same number of instructions are still told apart by the order of their slow and fast instructions.
> 3. **Pages**: the [controlled channel](/attacks-on-enclaves-controlled-channels#controlled-channel) sees only which page is in use, but counting the steps spent on each page reconstructs control flow instruction by instruction, as CopyCat showed.
> 4. **Caches**: a Prime+Probe measurement after every instruction shows which cache sets that one instruction touched ([cache attack classes](/cache-attack-classes)).
> 5. Zigzagger, a compiler defence against branch shadowing, replaces a secret branch with a conditional move and a short trampoline of jumps on the assumption that the jumps run too close together to separate. The SGX-Step authors stepped such a trampoline and saw every jump on its own. Defences therefore target the stepping itself (Question 12) or remove the secret dependence with constant-time code.

### Question 11. M-Step's numbers {#m-step-numbers}

M-Step single-steps TrustZone-M code on a Cortex-M33. Its authors report that a full RSA decryption took 8.74 million interrupts for 1.99 million steps with 7 multi-steps, that a stream of 2,000 resumable instructions needed 33,667 interrupts, and that a stream of restartable instructions produced 146 multi-steps in 3,868 interrupts. Compute the interrupts per step and the multi-steps per million interrupts, and explain what M-Step's streak limit trades.

> [!SOLUTION] Show solution
>
> 1. For the RSA decryption, $8.74/1.99 = 4.39$ interrupts per step and $7/8.74 = 0.80$ multi-steps per million interrupts.
> 2. The resumable stream needed $33{,}667/2{,}000 = 16.8$ interrupts per instruction; 29,337 of them were zero-steps and 2,334 partial-steps, which stop inside a resumable instruction after some of its transfers.
> 3. The restartable stream gave
>
>    $$
>    \frac{146}{3868} \times 10^{6} = 37{,}746
>    $$
>
>    multi-steps per million interrupts, about 38,000. The authors explain that their method cannot tell apart the boundaries between consecutive restartable instructions.
> 4. A Cortex-M core has no page tables, so M-Step reads progress from the latency itself. An interrupt that makes no progress shows the context-switch latency $L_0$, or a slightly larger $L_1$ when it lands in a restartable instruction or in the restore cycle of a resumed one. Only after $N$ such latencies in a row, the **streak limit**, does M-Step lengthen the interval by one cycle ([M-Step](/single-stepping-enclaves-and-mcus#m-step)).
> 5. A larger $N$ guards better against mistaking a genuine step for a stuck one, and pays with more zero-steps, which is why the resumable stream costs almost 17 interrupts per instruction. The trade worked for the attack: templates matched against one trace of RSA key generation recovered the secret primes, and the attack succeeded on all 10 keys tried.

### Question 12. AEX-Notify: the defence and its cost {#aex-notify}

Explain how AEX-Notify stops precise single-stepping on SGX. Its authors report that the best single-step rate they could reach against it was 22% with targeted cache contention, that resuming an enclave slows from 6,500 to 10,300 cycles, and that a system sees about one benign interrupt per million cycles. What is the chance of ten correct steps in a row, and what does the defence cost? Compare it with detecting interrupts through transactional memory.

> [!SOLUTION] Show solution
>
> 1. Precise stepping relies on a slow first instruction after the resume: clearing the accessed bit forces a page-walk assist that stretches it far beyond the timer's jitter, and the same bit then tells the attacker whether the victim made progress.
> 2. AEX-Notify (Constable and colleagues, USENIX Security 2023) lets an enclave register a trusted handler that runs after every asynchronous exit, before the interrupted code resumes. The handler decodes the next instruction with a constant-time disassembler, prefetches everything it will touch and jumps to it. An interrupt during this last phase restarts the handler, so the prefetch and the jump act as one step. The first instruction is now fast, which shrinks the window, and the handler itself touches the code page, so the accessed bit no longer reveals progress ([AEX-Notify](/single-stepping-enclaves-and-mcus#defences)).
> 3. The best rate was about 4% without interference and 22% with cache contention. The attacker cannot tell which steps succeeded, so ten correct steps in a row happen with probability
>
>    $$
>    0.22^{10} = 2.66 \times 10^{-7},
>    $$
>
>    about once in 3.8 million attempts.
> 4. The cost falls on interrupts only. Each resume takes $10{,}300 - 6{,}500 = 3{,}800$ cycles more, a 58% slower resumption, and with one benign interrupt per million cycles the overall overhead is $3{,}800/10^{6} = 0.38\%$.
> 5. T-SGX (Shih, Lee, Kim and Peinado, NDSS 2017) runs enclave code in hardware transactions that abort on every interrupt and stops after more than 10 aborts in a row. It costs 50% on average, needs transactional memory that many SGX processors lack, and decides by a threshold that benign interrupts can trip. AEX-Notify became part of Intel's SGX specification. It makes stepping imprecise but does not hide the latency of an interrupt that does land.

<Quiz id="q4" />

## Padding, randomisation and secure handling {#defences}

Questions 13 to 19 come from [defending against interrupt attacks](/defending-against-interrupt-attacks). The toy core there finishes each instruction before it takes an interrupt, every instruction has a fixed, documented length, and $r$ is the number of cycles the interrupted instruction still needs, counting the cycle of the request. The fixed entry cost is left out unless a question gives it.

### Question 13. What a defence must hide {#three-quantities}

An attacker with a cycle-accurate timer interrupts an enclave whose uninterrupted running time is already balanced. Which three quantities can it measure around interrupts? What security criterion did Busi and colleagues prove for their padded design, and why does it have two directions?

> [!SOLUTION] Show solution
>
> 1. The attacker measures the **interrupt latency**, from the request to the first instruction of its handler; the **resume-to-end time**, from the return into the enclave until the enclave finishes; and the **interrupt count**, how many interrupts the enclave accepts when the next one is raised shortly after every return ([what must be hidden](/defending-against-interrupt-attacks#threat-model)).
> 2. The start-to-end time of an uninterrupted call is the ordinary timing channel, which constant-time code removes. The interrupt defences assume it is already balanced.
> 3. Busi and colleagues (IEEE Computer Security Foundations Symposium, 2020) call two enclaves equivalent when no attacker program around them can tell them apart. Their criterion, **full abstraction**, requires that enclaves equivalent on the processor without interrupts stay equivalent with interrupts, and the other way round.
> 4. The first direction says that interrupts add no new attack. The second keeps the extended processor compatible with the old one: enclaves that could be told apart before can still be told apart.
> 5. Interrupts also have an architectural side: the enclave's registers, the saved state and the table of handler addresses need protection as well (Question 19).

### Question 14. Sizing the entry pad {#entry-pad}

A core's instructions take between 1 and 7 cycles, and entering a handler costs a fixed 4 cycles. Choose the smallest safe padding target $T$. An interrupt arrives in the third cycle of a 5-cycle instruction: how many cycles are padded before the handler and on the return, and when does the handler start? The enclave needs 20 cycles without interrupts, and the interrupt arrived in its cycle 9, counting its first cycle as cycle 0: how long does it run after the return?

> [!SOLUTION] Show solution
>
> 1. The target must be at least the longest instruction, since a request in the first cycle of a 7-cycle instruction leaves $r = 7$ and a smaller target would ask for a negative wait. The smallest safe target is $T = 7$ ([padding the entry](/defending-against-interrupt-attacks#entry-padding)).
> 2. A request in the third cycle of a 5-cycle instruction leaves $r = 5 - 2 = 3$ cycles.
> 3. The entry pad is $p_1 = T - r = 7 - 3 = 4$, and the handler starts $r + p_1 + 4 = 3 + 4 + 4 = 11$ cycles after the request, the value every interrupt sees. The worst case, $7 + 0 + 4 = 11$, is unchanged, so padding raises only the average latency.
> 4. On the return the core waits $p_2 = r = 3$ cycles, so the two pads add up to $p_1 + p_2 = T = 7$.
> 5. With $C = 20$ cycles of uninterrupted work and the request in cycle $a = 9$, $C - a - r$ cycles of enclave code remain after the interrupted instruction, so the resume-to-end time is
>
>    $$
>    \begin{aligned}
>    p_2 + (C - a - r) &= C - a\\
>    &= 20 - 9 = 11
>    \end{aligned}
>    $$
>
>    cycles, exactly what the enclave would still have needed from cycle 9 ([double padding](/defending-against-interrupt-attacks#double-padding)).

### Question 15. Why padding only at entry fails {#double}

A password check is balanced to 9 cycles on a toy core whose longest instruction takes 6 cycles. The ok path runs `CMP` (1 cycle), `JZ` (2), `MOV` (5) and `SUB` (1); the fail path runs `CMP` (1), `JZ` (2), `NOP` (1), `ADD` (2), `JMP` (2) and `SUB` (1). The attacker interrupts in cycle 3, the first cycle after the jump. What does it see without padding, with entry padding to $T = 6$, and with double padding? Show why double padding works for every cycle.

> [!SOLUTION] Show solution
>
> 1. Without padding the request meets the `MOV` with $r = 5$ on the ok path and the `NOP` with $r = 1$ on the fail path, so the latencies are 5 and 1.
> 2. With entry padding both latencies become 6. After the return, though, only `SUB` is left on the ok path (1 cycle), while `ADD`, `JMP` and `SUB` are left on the fail path ($2 + 2 + 1 = 5$ cycles). The cycles the interrupted instruction used are hidden before the handler, and the rest of the run is shorter by exactly those cycles, so the leak has moved to the resume-to-end time ([why the return needs padding](/defending-against-interrupt-attacks#double-padding)).
> 3. Double padding adds $p_2 = r$ after the return: $5 + 1 = 6$ on the ok path and $1 + 5 = 6$ on the fail path (Figure 3).
> 4. In general, with the request in cycle $a$ and $C$ cycles of uninterrupted work, the remaining time is $r + (C - a - r) = C - a$. It depends only on $C$, which balancing makes equal, and on $a$, which the attacker chose.
> 5. The program raises the interrupt in every cycle under each policy and compares what the attacker sees on the two paths; the second number of each triple is the resume-to-end time, and the third is the number of padding cycles before the handler, which Question 16 uses:
>
>    ```python title="padding.py" id="padding-core"
>    # Questions 15 and 16: entry padding, double padding, counting and the DMA observer (T = 6).
>    OK, FAIL, T = [1, 2, 5, 1], [1, 2, 1, 2, 2, 1], 6     # CMP JZ MOV SUB | CMP JZ NOP ADD JMP SUB
>    def locate(blocks, a):                   # the block running in cycle a and the cycles r it still needs
>        start = 0
>        for i, n in enumerate(blocks):
>            if a < start + n:
>                return i, start + n - a
>            start += n
>        return None, 0
>    def observe(prog, a, policy):            # (latency, resume-to-end, idle padding cycles), IRQ in cycle a
>        i, r = locate(prog, a)
>        p1, p2 = (T - r if policy != "none" else 0), (r if policy == "double" else 0)
>        return r + p1, p2 + sum(prog[i + 1:]), p1
>    def count(prog, policy, gap):            # IRQs taken when each comes `gap` cycles after the last resume
>        blocks, n = list(prog), 0
>        while n < 99 and locate(blocks, gap)[0] is not None:
>            i, r = locate(blocks, gap)
>            blocks, n = ([r] if policy == "double" else []) + blocks[i + 1:], n + 1
>        return n if n < 99 else "no progress"
>
>    for policy in ("none", "entry", "double"):
>        same = all(observe(OK, a, policy)[:2] == observe(FAIL, a, policy)[:2] for a in range(9))
>        print(f"{policy:6} cycle 3: ok {observe(OK, 3, policy)}, fail {observe(FAIL, 3, policy)}, same: {same}")
>    for policy, gap in (("entry", 0), ("double", 0), ("double", 1)):
>        print(f"count, {policy} gap {gap}: ok {count(OK, policy, gap)}, fail {count(FAIL, policy, gap)}")
>    ```
>
>    ```text id="padding-out"
>    none   cycle 3: ok (5, 1, 0), fail (1, 5, 0), same: False
>    entry  cycle 3: ok (6, 1, 1), fail (6, 5, 5), same: False
>    double cycle 3: ok (6, 6, 1), fail (6, 6, 5), same: True
>    count, entry gap 0: ok 4, fail 6
>    count, double gap 0: ok no progress, fail no progress
>    count, double gap 1: ok 8, fail 8
>    ```
>
>    Only double padding makes the latency and the resume-to-end time equal in all nine cycles.

![Four timelines with T = 6, one cycle per box width. Ok path on the interrupt: CMP, JZ, then the interrupt request at the start of cycle 3, the 5 cycles the MOV still needs and 1 padding cycle before the handler, a latency of 5 + 1 = 6. Ok path after the return: 5 padding cycles and SUB, a resume-to-end time of 5 + 1 = 6. Fail path on the interrupt: CMP, JZ, the 1-cycle NOP and 5 padding cycles, a latency of 1 + 5 = 6. Fail path after the return: 1 padding cycle, then ADD, JMP and SUB, a resume-to-end time of 1 + 5 = 6.](figures/double-padding.svg)

*Figure 3. Double padding for an interrupt in cycle 3. The cycles hidden before the handler are paid back after the return, so both paths show 6 and 6.*

<Quiz id="q5" />

### Question 16. Counting interrupts, and a DMA observer {#count-dma}

Take the two paths of Question 15. With entry padding only, the attacker raises the next interrupt in the first cycle after every return. How many interrupts does each path accept? What happens under double padding with the same strategy, and with an interrupt one cycle after each return? Finally, a DMA engine that issues a memory request in every cycle shares the bus with the core, and padding cycles use no memory. What does it learn from the interrupt in cycle 3?

> [!SOLUTION] Show solution
>
> 1. With entry padding only, each interrupt ends exactly one instruction, so the count is the number of instructions on the path: 4 on the ok path and 6 on the fail path, although both take 9 cycles. This is the counting channel that the Nemesis authors pointed out ([counting interrupts](/defending-against-interrupt-attacks#counting)).
> 2. Under double padding the return pad is itself interruptible. An interrupt in the first cycle after a return lands in the pad, the core finishes the pad inside the padded window and returns with the same pad again, so the enclave never moves on and the attacker only zero-steps.
> 3. With an interrupt one cycle after each return, each interrupt advances the enclave by exactly one cycle, whatever instruction is running. The enclave finishes once at most one cycle remains, so both paths accept $9 - 1 = 8$ interrupts.
> 4. The DMA engine sees which of its requests are served at once. Between the interrupt and the handler, the bus is idle for the $p_1 = T - r$ padding cycles: 1 cycle on the ok path and 5 on the fail path, which gives $r$ back. Bognar, Van Bulck and Piessens found this channel (IEEE Symposium on Security and Privacy, 2022).
> 5. The fixes are to turn DMA off while an enclave runs, with care for requests already in flight, or to make padding cycles issue the same bus traffic as real instructions. The [bus contention chapter](/bus-contention-and-dma-timing-channels) treats DMA observers in general.

### Question 17. Random delays: the defence and its cost {#random}

Instead of padding, a designer adds to every interrupt a delay drawn uniformly from 0 to 31 cycles. On the unpadded core of Question 15, the raw latencies in cycle 3 are 5 and 1. How likely is one run to reveal the path, how many runs give the attacker a 99% chance, and what does the defence cost? Which attacker does randomisation suit?

> [!SOLUTION] Show solution
>
> 1. The ok path now shows 5 to 36 cycles and the fail path 1 to 32. A latency from 5 to 32 could come from either path. Only 1 to 4 (fail) and 33 to 36 (ok) decide, so with a gap of $\Delta = 4$ between the raw latencies and $R = 32$ delay values, one run decides with probability
>
>    $$
>    P_1 = \frac{\Delta}{R} = \frac{4}{32} = 0.125.
>    $$
>
> 2. With $n$ independent runs, $P_n = 1 - (1 - 0.125)^n$. A 99% chance needs
>
>    $$
>    n \ge \frac{\ln 0.01}{\ln 0.875} = 34.5,
>    $$
>
>    so 35 runs. On average the first decisive run comes after $R/\Delta = 8$ runs, and the means of the two paths still differ by 4 cycles, so plain averaging works too ([randomised delays](/defending-against-interrupt-attacks#random-delay)).
> 3. The cost is an average of $31/2 = 15.5$ extra cycles per interrupt, a worst case 31 cycles longer, and a source of random numbers. The resume-to-end times (1 and 5) and the counts (4 and 6) are untouched, so a random delay must be combined with other defences.
> 4. Randomisation suits attackers who need many precisely placed interrupts in one run, or who get only one run. ChaosINTC (Zhu and colleagues, ACM/IEEE Design Automation Conference, 2023) delays the delivery of each interrupt by a variable time against the frequent interrupts of stepping, isolates and checks the handlers, and reports marginal hardware and performance cost on a RISC-V core on an FPGA. The M-Step authors prototyped a delay of fewer than 10 cycles for TrustZone-M.
> 5. On a small core with exact timings, double padding removes the latency channel completely, while a random delay only blurs it.

### Question 18. A proof that did not secure the chip {#gap}

SancusV, the padded design of Busi and colleagues, came with a proof of full abstraction, yet a later audit attacked its implementation. How can a correct proof leave a design insecure? Give three of the mismatches that were found and the fix for each.

> [!SOLUTION] Show solution
>
> 1. A proof covers what its model contains: one enclave, one timer that may interrupt in any cycle, and documented cycle counts with a longest instruction of 6 cycles ([how the defences are evaluated](/defending-against-interrupt-attacks#evaluation)).
> 2. Bognar, Van Bulck and Piessens audited the implementation against that model. They found no error in the proof's reasoning, but seven false assumptions about the implementation and two attacker capabilities that the model left out, and each led to an attack.
> 3. On the real openMSP430, a non-jump instruction after `reti` takes one extra cycle, and so does interrupt handling after `reti`. With two well-timed interrupts the attacker's second handler starts in cycle 23 or 24, depending on which instruction the first interrupt hit, a complete bypass. The fix is to model the hardware's real timing.
> 4. A write to program memory takes 7 cycles, beyond the assumed 6, and Sancus's cryptographic instructions take thousands of cycles. The padding counter has 3 bits and starts at 6, so a longer instruction makes it underflow. The fix is to derive $T$ from the hardware description, and to abort and restart long instructions on an interrupt or forbid them in enclaves.
> 5. The watchdog timer raises cycle-accurate interrupts that get no padding, so padding must be triggered by every interrupt source. The DMA observer of Question 16 needs DMA turned off during enclave execution, and the `reti` and interrupt-control flaws of Question 19 need fixes in the interrupt logic. The lesson for evaluation is to test the implementation the way an attacker would: every cycle, every interrupt source, every bus initiator.

### Question 19. Secure interrupt handling: the defence and its cost {#handling}

Besides timing, an interrupt hands control to code the attacker wrote. What must a secure design do about the registers, the stack pointer and the table of handler addresses? Compare the costs of hardware padding in SancusV, firmware padding in openIPE and disabling interrupts in software.

> [!SOLUTION] Show solution
>
> 1. **Registers.** They must be saved and cleared before the untrusted handler runs, and restored on the return. Busi and colleagues found that saving them in memory the enclave can access breaks the equivalence their proof needs, so SancusV saves them in a hardware backup register file. The restore must also happen exactly once: the audit found that `reti` did not clear the flag marking the backup as full ([secure interrupt handling](/defending-against-interrupt-attacks#secure-handling)).
> 2. **The stack pointer.** The MSP430 pushes the program counter and status register onto the stack. A stack pointer aimed into protected memory makes the hardware write into the enclave, and one aimed into unprotected memory exposes the saved program counter. A secure design switches to a trusted stack in hardware or refuses the push.
> 3. **The vector table.** Whoever owns it decides where every interrupt goes. openIPE's firmware scheme (Bognar and Van Bulck, IEEE EuroS&P 2025) sends every interrupt through a trusted dispatcher with a split vector table, and on TrustZone-M the M-Step authors point the non-secure vector table at a secure trampoline. An enclave must not change the interrupt-enable bit, the vector table or the timer either.
> 4. **Costs.** SancusV grew from 1,239 to 1,499 slice registers ($+260$, or 21%) and from 2,712 to 2,854 LUTs (5.2%), and 249 of the extra registers save the state. openIPE's firmware padding costs 674 bytes of software and a worst-case latency of 417 cycles against 6 for an unprotected switch, 69.5 times longer, but it is deterministic, so a real-time system can budget it.
> 5. Disabling interrupts in software costs 8 bytes and 6 cycles, but an interrupt that arrives before the disabling instruction is unprotected, and the system loses low-latency interrupts and secure scheduling while a malicious enclave can keep the processor forever.

## The latency lab on PicoRV32 {#lab}

Questions 20 to 22 come from [the latency lab](/lab-interrupt-latency-on-picorv32), which fires one interrupt at every cycle of a short program on PicoRV32 in RTL simulation. They take the rule the lab measured for its design with a zero-wait memory: an interrupt at offset $d$ inside an instruction whose last cycle is offset $b$ reaches the handler fetch after $L = 4 + (b - d)$ cycles. Instruction lengths are those of the PicoRV32 documentation: 3 cycles for an ALU instruction or a direct jump, 5 for a load, a store or a taken branch, $4 + \mathrm{steps}(s)$ for a shift by $s$ with $\mathrm{steps}(s) = \lfloor s/4 \rfloor + (s \bmod 4)$, 40 for a division and 72 for `mulh`.

### Question 20. Reading a sawtooth {#sawtooth}

Firmware runs `add`, `lw`, `sll` by an unknown amount and `sw`, and offset 1 is the first cycle of the `add`. A sweep of offsets 1 to 21 gives the latencies in Figure 4. How long is the shift, what latency does an interrupt at offset 11 see, which address does the handler find in q0, and which shift amounts are possible?

![A scatter plot of the latency against the interrupt offset from 1 to 21. The points form four falling teeth: add at offsets 1 to 3 with latencies 6, 5, 4; lw at offsets 4 to 8 falling from 8 to 4; sll at offsets 9 to 16 falling from 11 to 4; sw at offsets 17 to 21 falling from 8 to 4. Every tooth falls by one cycle per offset and ends on a dashed floor at latency 4.](figures/sawtooth.svg)

*Figure 4. A latency sweep over four instructions. Each tooth is one interrupted instruction, and its width is the instruction's cycle count.*

> [!SOLUTION] Show solution
>
> 1. Inside a tooth the latency falls by one cycle per offset and ends at 4, and every jump upwards marks the start of a new instruction. The teeth are 3, 5, 8 and 5 offsets wide, and each peaks at its cycle count plus 3: 6, 8, 11 and 8 ([one sawtooth per instruction](/lab-interrupt-latency-on-picorv32#sawtooth)).
> 2. The shift occupies offsets 9 to 16, so it takes 8 cycles and needs $8 - 4 = 4$ shift steps.
> 3. At offset 11 the shift's last cycle is $b = 16$, so
>
>    $$
>    L = 4 + (16 - 11) = 9.
>    $$
>
> 4. The handler's q0 holds the address where the program will resume, which is the store after the shift. Reading q0 as the address of the interrupted instruction is a common mistake; the testbench names each tooth from the previous tooth's q0.
> 5. Four steps come from $\lfloor s/4 \rfloor + (s \bmod 4) = 4$, which holds for $s = 7$, 10, 13 and 16. The sweep reveals the step count of the secret shift and leaves four candidates.

<Quiz id="q6" />

### Question 21. How much a secret shift reveals {#shift}

A secret shift amount $s$, equally likely to be any value from 0 to 31, is used in `sll`, and the attacker fires one interrupt at offset 3 of the shift. Which latencies can it see, which amounts give a latency of 10, and how many bits of the 5-bit secret does one measurement reveal on average?

> [!SOLUTION] Show solution
>
> 1. The shift takes $4 + \mathrm{steps}(s)$ cycles, so its last cycle is offset $4 + \mathrm{steps}(s)$ and an interrupt at offset 3 sees
>
>    $$
>    \begin{aligned}
>    L &= 4 + \big(4 + \mathrm{steps}(s) - 3\big)\\
>    &= 5 + \mathrm{steps}(s).
>    \end{aligned}
>    $$
>
> 2. The step count runs from 0 (for $s = 0$) to 10 (for $s = 31$), so the latency takes the 11 values from 5 to 15 ([a shift by a secret amount](/lab-interrupt-latency-on-picorv32#shift)).
> 3. A latency of 10 means 5 steps, which $s = 11$, 14, 17 and 20 give.
> 4. Writing $s = 4q + m$ with $q$ from 0 to 7 and $m$ from 0 to 3, the step count $q + m$ takes the values 0 to 10 for 1, 2, 3, 4, 4, 4, 4, 4, 3, 2 and 1 amounts. One measurement therefore reveals, on average,
>
>    $$
>    \sum_{k} \frac{c_k}{32} \log_2 \frac{32}{c_k} = 3.33 \text{ bits}
>    $$
>
>    of the 5, where $c_k$ is the number of amounts with $k$ steps.
> 5. The total running time leaks the same step count. What the interrupt adds is a measurement of one instruction in the middle of a program, free of the noise of everything around it. Building PicoRV32 with its barrel shifter makes every shift as fast as any other ALU instruction and removes the leak.

### Question 22. Choosing the padding target: the defence and its cost {#pad-target}

The lab adds a unit that holds the handler's first fetch until $T$ cycles after the request, so the padded latency is $\max(L, T)$. What target would protect the program of Question 20 alone, what target does the unit need on the lab's design with the divider, and what on a design with the multiplier? What does padding cost that program, and what does entry padding leave open?

> [!SOLUTION] Show solution
>
> 1. The program's largest latency is 11, at the first cycle of the shift, so $T = 11$ would hide it. The unit does not know which code is running, though, so the target has to cover the slowest instruction the core can execute ([padding the interrupt entry](/lab-interrupt-latency-on-picorv32#padding)).
> 2. With the divider the slowest instruction takes 40 cycles, so $T = 40 + 3 = 43$. With the multiplier, `mulh` takes 72 cycles and $T = 72 + 3 = 75$.
> 3. An interrupt already pending when the handler executes `retirq` waits until one whole instruction has run, $\mathrm{CPI} + 4$ cycles from the resume, which the lab measured as 44 cycles before a division; before `mulh` it would be 76. Counted from the request, that wait also includes the time the handler ran, so no fixed $T$ counted from the request covers it.
> 4. The program's latencies over its 21 offsets sum to $15 + 30 + 60 + 30 = 135$, an average of 6.43 cycles. Padded to 43, each interrupt waits 36.6 cycles longer on average, 6.7 times as long; padded to 75, 11.7 times. This is why padded designs keep long multi-cycle instructions out of protected code or make them interruptible.
> 5. Entry padding alone leaves the resume-to-end time and the interrupt count open, as Questions 15 and 16 showed, and it does not stop a handler from single-stepping the victim.

## Bus contention {#bus}

Questions 23 to 26 come from [bus contention channels](/bus-contention-and-dma-timing-channels), where a DMA engine owned by the attacker shares a memory bank with the victim and needs no interrupt at all.

### Question 23. Why memory protection does not help {#shared}

On a TrustZone-M microcontroller every protection unit is configured correctly, the victim disables interrupts while it handles a PIN, and the attacker's DMA engine may read only the attacker's own memory. Explain how BUSted still reads the PIN, and why the channel is called transient-state. What obstacles does a spy on a microcontroller face that a spy on a desktop does not, and how does it overcome them?

> [!SOLUTION] Show solution
>
> 1. Protection units check addresses, and every access here is allowed. The victim's data and the spy's data can sit in different regions of the same SRAM bank, and the bank has one port. When the processor and the DMA engine ask for it in the same cycle, the arbiter makes one of them wait, so the time of the spy's transfer depends on whether the victim used the bank in that cycle ([the bus as shared state](/bus-contention-and-dma-timing-channels#shared-state)).
> 2. The channel is **transient-state** (stateless or contention-based): it exists only while two parties compete for the port and leaves no trace afterwards, unlike a cache line that the spy can inspect later. The spy must catch the contention in the cycle it happens.
> 3. Rodrigues, Oliveira and Pinto (IEEE Symposium on Security and Privacy, 2024) list four obstacles: the bus keeps no state, there is usually one core, the victim cannot be interrupted, and a PIN typed once gives one run.
> 4. Their answer is the **hardware gadget**: timers, DMA channels, event systems and configurable logic, programmed to act without the processor. A detect gadget starts a timer with a DMA transfer whose write stops the timer and flags a count above the uncontended value, a record gadget copies a free-running timer into memory on each trigger, and trigger and counter gadgets fire the probes at the right cycles ([hardware gadgets](/bus-contention-and-dma-timing-channels#gadgets)).
> 5. The PIN came out in every run on two Armv8-M boards. As a covert channel the effect worked on all 11 microcontrollers the authors tried, including a RISC-V part, with a capacity of 6.16 bits per 8-bit transmission on ten of them.

### Question 24. Probe latencies under round robin {#probe}

A round-robin bus gives the winner the bank for a quantum of 4 cycles, and a DMA probe reads the shared bank and then spends 3 cycles writing a timer register on another port. The victim's only bank access is a store in cycle 20 on one path and in cycle 26 on the other, and the processor wins a tie at the start of the run. Which probe cycles separate the paths, and what latencies does the spy see? What happens to the victim when the probe comes a cycle or two before the store?

> [!SOLUTION] Show solution
>
> 1. A probe issued in cycle $p$ and granted in cycle $g$ takes $L = (g - p) + Q + W$ cycles, so the uncontended latency is $4 + 3 = 7$ ([how contention becomes a delay](/bus-contention-and-dma-timing-channels#contention)).
> 2. A probe in the store's own cycle loses the tie and waits a whole quantum: $4 + 7 = 11$. One, two and three cycles later it waits for the rest of the quantum: 10, 9 and 8. Four cycles later the bank is free again and the probe takes 7.
> 3. Probes in cycles 20 to 23 read 11, 10, 9 and 8 on the first path and 7 on the second, and probes in cycles 26 to 29 the other way round, so eight cycles separate the paths and any one of them is enough.
> 4. A probe in cycle 18 or 19 comes first and holds the bank, so the spy sees 7 and the victim's store waits 2 or 3 cycles instead. The victim runs longer, which a stopwatch around the call would see.
> 5. The program models the bank cycle by cycle. Question 26 uses its last two lines:
>
>    ```python title="bus.py" id="bus-core"
>    # Questions 24 and 26: one SRAM bank, a victim store and a DMA probe; quantum Q = 4, timer write W = 3.
>    Q, W = 4, 3
>
>
>    def bank(store, p, policy="rr"):
>        """(probe latency, cycles the store waited) for a DMA probe issued in cycle p."""
>        free, waited, lat = 0, None, None
>        for t in range(200):
>            cpu = waited is None and t >= store
>            dma = lat is None and t >= p
>            if policy == "tdm":              # the CPU owns slots starting at 0, 2Q, ...; the DMA those at Q, 3Q, ...
>                cpu, dma = cpu and t % (2 * Q) == 0, dma and t % (2 * Q) == Q
>            if t >= free and cpu:            # round robin: the DMA was served last, so the CPU wins the tie
>                free, waited = t + Q, t - store
>            elif t >= free and dma:
>                free, lat = t + Q, t - p + Q + W
>        return lat, waited
>
>
>    for policy in ("rr", "tdm"):
>        for s in (20, 26):
>            print(f"{policy:3} store {s}: probes 18-31 {[bank(s, p, policy)[0] for p in range(18, 32)]}")
>            print(f"    store waits {[bank(s, p, policy)[1] for p in (18, 19, 99)]} with probes in 18, 19, none")
>    ```
>
>    ```text id="bus-out"
>    rr  store 20: probes 18-31 [7, 7, 11, 10, 9, 8, 7, 7, 7, 7, 7, 7, 7, 7]
>        store waits [2, 3, 0] with probes in 18, 19, none
>    rr  store 26: probes 18-31 [7, 7, 7, 7, 7, 7, 7, 7, 11, 10, 9, 8, 7, 7]
>        store waits [0, 0, 0] with probes in 18, 19, none
>    tdm store 20: probes 18-31 [9, 8, 7, 14, 13, 12, 11, 10, 9, 8, 7, 14, 13, 12]
>        store waits [4, 4, 4] with probes in 18, 19, none
>    tdm store 26: probes 18-31 [9, 8, 7, 14, 13, 12, 11, 10, 9, 8, 7, 14, 13, 12]
>        store waits [6, 6, 6] with probes in 18, 19, none
>    ```

<Quiz id="q7" />

### Question 25. Timing the keypad probes {#keypad}

A keypad routine scans 16 keys in a loop of 40 cycles per iteration, starting at victim cycle 2000, and profiling shows that a pressed key makes a probe at offset 9 of its iteration contend. A trigger gadget fires one probe per iteration and a counter gadget counts them. In which cycles are keys 0, 11 and 15 probed, and what does a counter value of 11 mean? Why does profiling pick an offset one cycle after the store instead of the store's own cycle?

> [!SOLUTION] Show solution
>
> 1. Key $k$ is checked in cycle
>
>    $$
>    c_k = 2000 + 9 + 40k,
>    $$
>
>    so key 0 in cycle 2009, key 11 in cycle 2449 and key 15 in cycle 2609 ([the keypad PIN](/bus-contention-and-dma-timing-channels#keypad)).
> 2. When the detect gadget reports contention, a read-secret gadget copies the counter. A value of 11 means that eleven probes passed quietly and the twelfth, in cycle 2449, met the store: key 11 was pressed.
> 3. The two paths store in different cycles: a newly pressed key is stored to the PIN buffer at offset 8, and any other key to a dummy buffer at a later offset. Either store comes after the previous iteration's probe, so when a probe meets a store in the store's own cycle, the processor was the last initiator served. Round robin then breaks the tie for the DMA engine, the store waits instead, and the probe reads the uncontended 7 on both paths. (In Question 24 the processor won because nothing had been served yet at the start of the run.) One cycle later the store already holds the bank, and the probe waits whatever the tie rule. The spy needs none of this reasoning, because profiling finds the offset.
> 4. Each scan yields the counter value of the pressed key, or nothing, so the scans with a key give the PIN digit by digit from a single entry. BUSted's own illustration used a base cycle of 1000, an offset of 14 and 50 cycles per iteration.
> 5. The victim's start is shifted by the secure firmware's world switch, so the spy first finds the base cycle by recording a trace of the whole call. A small microcontroller is deterministic, so that trace stays valid for later runs.

### Question 26. Arbitration defences and their costs {#arbitration}

Keep the bus of Question 24 and compare four defences: separate banks, disabling DMA while the victim runs, giving the DMA engine fixed priority, and time-division multiplexing (TDM), in which slots of 4 cycles alternate between the processor, from cycle 0, and the DMA engine, and an initiator may start only at the beginning of its own slot. What does each cost, and what does TDM do to the probe and to the victim?

> [!SOLUTION] Show solution
>
> 1. **Separate banks** remove the arbitration between the domains, and BUSted's authors call this the most effective countermeasure. Many microcontrollers have a single bank, such as the 16 KiB of the SAM L11 board in the paper, and code copied from flash into SRAM brings instruction fetches into the shared bank ([closing the channel at the bus](/bus-contention-and-dma-timing-channels#defences)).
> 2. **Disabling DMA** removes the spy's initiator, at a cost to every peripheral that relies on DMA during that time.
> 3. **DMA priority** stops the probe from losing a tie, but a granted transfer cannot be cut short, so a probe that arrives while the store holds the bank still waits. The attacker's DMA engine can also starve the processor, a denial of service.
> 4. **TDM** makes the probe's latency depend only on where it falls in the slot pattern: the program's TDM lines give 14, 13, 12, 11, 10, 9, 8 and 7 over one period of 8 cycles, the same for both stores, an average of 10.5 against 7 without TDM. Each initiator can also use at most half of the bank's cycles even when the other is idle. Wang, Ferraiuolo and Suh (IEEE HPCA, 2014) applied this temporal partitioning to a shared memory controller.
> 5. TDM shifts the cost onto the victim's own timing: the store asked in cycle 20 waits 4 cycles for the processor's slot at 24, and the one asked in cycle 26 waits 6 for the slot at 32 (Figure 5). A stopwatch around the call sees a 2-cycle difference, so the victim must still be balanced against the slot pattern.

![A strip of slots on a cycle axis from 16 to 36, alternating between the CPU and the DMA engine, each 4 cycles wide: CPU from 16, DMA from 20, CPU from 24, DMA from 28, CPU from 32. Row two: a store asked in cycle 20 waits 4 cycles for the CPU slot at 24. Row three: a store asked in cycle 26 waits 6 cycles for the CPU slot at 32. Row four: a probe asked in cycle 21 waits for the DMA slot at 28, reads the bank for 4 cycles and writes the timer for 3, a latency of 14 on both paths.](figures/tdm.svg)

*Figure 5. TDM arbitration. The probe's latency no longer depends on the victim, but the victim's run time now depends on where its store falls in the slot pattern.*

## Timing countermeasures on microcontrollers {#mcu}

The last four questions come from [timing countermeasures on microcontrollers](/mcu-timing-countermeasures). They use the default two-stage Ibex without the branch-target ALU and its data-independent timing (DIT) mode as documented: with the mode on, a branch that falls through takes 3 cycles instead of 1, a division by zero takes 37 instead of 2, and the default fast multiplier is unchanged.

### Question 27. The cost of data-independent timing {#dit-cost}

A firmware routine runs in 12,000 cycles on Ibex with the fast multiplier. It executes 900 conditional branches, of which 600 are taken, and 10 divisions, 2 of them by zero. How many cycles does it take with the DIT mode on? How would the overhead change on a core with the branch-target ALU, and why is the mode cheap for code that is already constant time?

> [!SOLUTION] Show solution
>
> 1. Only branches that fall through and divisions by zero get slower ([the cost of the mode](/mcu-timing-countermeasures#dit-pin)):
>
>    $$
>    \Delta = 2\,n_{\text{nt}} + 35\,n_{\text{div0}}.
>    $$
>
> 2. Here $n_{\text{nt}} = 900 - 600 = 300$ and $n_{\text{div0}} = 2$, so
>
>    $$
>    \Delta = 2 \times 300 + 35 \times 2 = 670.
>    $$
>
>    The routine takes 12,670 cycles, an overhead of 5.58%.
> 3. With the branch-target ALU a taken branch takes 2 cycles, so the same routine would run in $12{,}000 - 600 = 11{,}400$ cycles with the mode off. The mode makes every conditional branch take 3 cycles, one more for each of the 600 taken branches as well, so it adds 1,270 cycles and the routine again takes 12,670, an overhead of 11.1%.
> 4. Constant-time code has few branches on data. A loop pays the 2 cycles once, when its closing branch falls through at the end, so for such code the mode costs a few cycles per call.
> 5. The mode is bit 1 of the machine-mode CSR at address 0x7C0, which resets to 0 and exists only in an Ibex built with the `SecureIbex` parameter. Machine-mode firmware must set it, and can read the bit back to learn whether the core supports it ([switching the mode on](/mcu-timing-countermeasures#dit-switch)).

<Quiz id="q8" />

### Question 28. Data-independent timing and an early exit {#early-exit}

A four-digit PIN check returns at the first wrong digit. Compiled for RV32IMC, each iteration of its loop runs two `add`s, two `lbu` byte loads, an `addi`, a `bne` that leaves on a mismatch and a `bne` that closes the loop. A colleague proposes switching on DIT instead of rewriting the loop. How many cycles does each right digit add with the mode off and on, and is the colleague right?

> [!SOLUTION] Show solution
>
> 1. With the mode off, an iteration that continues takes
>
>    $$
>    1 + 1 + 2 + 2 + 1 + 1 + 3 = 11
>    $$
>
>    cycles: the two adds, the two loads, `addi`, the mismatch branch falling through and the loop branch taken.
> 2. With the mode on, the mismatch branch takes 3 cycles even when it falls through, so an iteration takes 13 cycles.
> 3. Each right leading digit adds one iteration, so the leak grows from 11 to 13 cycles per digit. The colleague is wrong: the mode makes each instruction's duration independent of its operands, but the number of iterations still follows the PIN ([what the mode leaves alone](/mcu-timing-countermeasures#dit-limits)).
> 4. The fix is the constant-time comparison, which ORs together the XOR of each pair of digits and tests once; its only branch depends on the loop counter. Its iteration is the two adds, two loads, `addi`, `xor`, `or` and the loop branch, 12 cycles when the branch is taken, and with the mode on only the final fall-through gets slower, by 2 cycles.
> 5. Arm's DIT bit, Intel's DOIT mode and RISC-V's Zkt extension promise data-independent timing for listed instructions but do not cover branches the way Ibex's mode does, so on those processors secret branches stay the programmer's problem ([the three promises compared](/crypto-instructions-and-accelerators#dit-doit)).

### Question 29. Dummy instructions: the defence and its cost {#dummies}

Ibex can insert dummy instructions at random intervals. In the model of the home chapter, the gap between dummies is drawn uniformly from 0 to 15 real instructions, each dummy is an add, an AND, a multiply (3 cycles) or a division (37 cycles with DIT on) with equal probability, and each real instruction takes 1 cycle. What does the feature cost per real instruction? A fault attacker who fires a glitch at the most likely cycle hits its target with probability 4% per attempt: how many attempts give it a 50% chance? Which attackers does the feature slow down, and what must firmware do at boot?

> [!SOLUTION] Show solution
>
> 1. A dummy costs $(1 + 1 + 3 + 37)/4 = 10.5$ cycles on average, and one dummy comes per $15/2 = 7.5$ real instructions on average, so the feature adds $10.5/7.5 = 1.4$ cycles per real instruction. Code that ran at one instruction per cycle becomes 2.4 times slower, and the divisions are most of the cost ([what dummies buy](/mcu-timing-countermeasures#dummy-model)).
> 2. With independent attempts, the chance of at least one hit in $n$ is $1 - 0.96^n$, and a 50% chance needs
>
>    $$
>    n \ge \frac{\ln 0.5}{\ln 0.96} = 16.98,
>    $$
>
>    so 17 attempts against 1 without dummies.
> 3. A timing attacker who can repeat the victim averages the jitter away, because it is noise with a fixed mean. The feature suits attackers with a single run and attackers who need cycle-exact alignment, such as a [fault injector](/why-faults-happen-timing-violations).
> 4. A linear-feedback shift register picks the intervals and operations, and its seed is a build parameter. If it starts from the same seed after every reset, the pattern repeats in every run and a fault attacker who resets the device sees no jitter at all. Firmware must re-seed it at every boot through the `secureseed` CSR at 0x7C1 with values from a true random number generator ([dummy instruction insertion](/mcu-timing-countermeasures#dummy)).
> 5. Dummies do not count in `minstret` and do not count as a debugger step, but they take cycles and show in `mcycle`, so an attacker who counts steps sees the same real instructions as before.

### Question 30. Whiteboard: an interrupt-safe PIN service {#whiteboard}

Design the PIN check of a smart lock on a RISC-V microcontroller with an Ibex-like core. The check runs in machine mode, isolated by PMP from an untrusted real-time operating system that owns a timer interrupt and can program a DMA engine, and the SRAM has one bank. Say which observer each measure stops, how you would evaluate the design before tape-out, and what it costs.

> [!SOLUTION] Show solution
>
> 1. **Name the observers.** An end-to-end observer times the call, an interrupt observer reads latencies and counts steps, a bus observer owns the DMA engine, and a fault attacker needs to know when the decisive branch runs. No single defence covers all of them ([which defence for which attacker](/mcu-timing-countermeasures#matrix)).
> 2. **The code.** Use the constant-time comparison, so that the instruction sequence and the addresses do not depend on the PIN; this alone answers the end-to-end, counting and bus observers. Switch on the DIT mode for the operand-dependent cases, use aligned accesses, and keep the instruction cache and branch predictor out of the check.
> 3. **Interrupts.** Keep `mtimecmp` and the trap vector in machine mode, so the operating system cannot aim a cycle-exact interrupt at the check, and save and clear registers in machine mode before any untrusted handler runs. If the operating system needs low-latency interrupts during the check, pad both entry and return to a target $T$ derived from the hardware description, for every interrupt source.
> 4. **The bus.** One bank rules out partitioning. The constant-time loop already makes each load happen in the same cycle for every PIN; to be safe against compiler or core changes, disable DMA during the check or arbitrate with TDM, and accept the loss of DMA bandwidth for that window.
> 5. **Faults.** Turn on dummy instructions around the check only, re-seeded from the true random number generator at boot; in the model of Question 29 they cost 1.4 cycles per real instruction.
> 6. **Evaluation.** In RTL simulation, raise an interrupt in every cycle of every path and compare the latency, the resume-to-end time and the count, as the lab does; probe the bank in every cycle and require that no row survives pruning, as for BUSted's template; and run a [fixed-versus-random test](/testing-for-timing-leaks-welch-and-dudect#dudect) on end-to-end times. Then audit the implementation against the model, as the SancusV audit did.
> 7. **Cost.** The DIT mode costs a few cycles for this loop, padding costs up to $T$ cycles per interrupt at entry and again at the return, and disabling DMA delays peripherals for the length of the check.

## From here to power analysis {#next}

Every observer in this part measured time: the latency of an interrupt, the number of steps, or the delay of a bus transfer. The next part measures the supply current instead, starting with [why power consumption reveals data](/why-power-leaks). Ibex's DIT mode is a useful bridge, because it equalises cycles while the datapath still switches more or fewer wires for different operands.

## Sources {#sources}

- Van Bulck, Piessens and Strackx, "Nemesis: Studying Microarchitectural Timing Leaks in Rudimentary CPU Interrupt Logic", ACM CCS 2018.
- Van Bulck, Piessens and Strackx, "SGX-Step: A Practical Attack Framework for Precise Enclave Execution Control", SysTEX 2017.
- Constable et al., "AEX-Notify: Thwarting Precise Single-Stepping Attacks through Interrupt Awareness for Intel SGX Enclaves", USENIX Security 2023.
- Rodrigues, Bognar, Pinto and Van Bulck, "M-Step: A Single-Stepping Framework for Side-Channel Analysis on TrustZone-M", USENIX Security 2026.
- Moghimi, Van Bulck, Heninger, Piessens and Sunar, "CopyCat: Controlled Instruction-Level Attacks on Enclaves", USENIX Security 2020.
- Shih, Lee, Kim and Peinado, "T-SGX: Eradicating Controlled-Channel Attacks Against Enclave Programs", NDSS 2017.
- Busi et al., "Provably Secure Isolation for Interruptible Enclaved Execution on Small Microprocessors", IEEE CSF 2020.
- Bognar, Van Bulck and Piessens, "Mind the Gap: Studying the Insecurity of Provably Secure Embedded Trusted Execution Architectures", IEEE S&P 2022.
- Bognar and Van Bulck, "openIPE: An Extensible Memory Isolation Framework for Microcontrollers", IEEE EuroS&P 2025.
- Zhu et al., "ChaosINTC: A Secure Interrupt Management Mechanism against Interrupt-based Attacks on TEE", DAC 2023.
- Rodrigues, Oliveira and Pinto, "BUSted!!! Microarchitectural Side-Channel Attacks on the MCU Bus Interconnect", IEEE S&P 2024.
- Wang, Ferraiuolo and Suh, "Timing Channel Protection for a Shared Memory Controller", IEEE HPCA 2014.
- YosysHQ, PicoRV32 README and source; lowRISC, Ibex documentation (security features, pipeline details, control and status registers).
- Texas Instruments, MSP430x1xx Family User's Guide (interrupt processing and instruction cycles).
