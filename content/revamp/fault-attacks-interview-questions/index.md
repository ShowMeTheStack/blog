---
title: "Fault Attacks and Countermeasures in Interview Questions"
slug: "fault-attacks-interview-questions"
date: "2026-12-24"
updated: "2026-12-24"
description: "Interview questions on fault injection: why timing faults happen, how the techniques compare, fault models, differential fault analysis, the Bellcore attack, Rowhammer and its defences, faults from software, faults against memory protection and secure boot, how campaigns are evaluated, and the countermeasures in hardware and software, each with a worked answer that links to the chapter teaching it."
tags: [hardware-security, interview-questions, fault-injection, dfa, rowhammer, glitching, countermeasures]
series: "hardware-security"
series_order: 137
teaches: [hws-question-bank-fault-attacks]
mentions: [hws-setup-time-violation, hws-fault-model-parameters, hws-bellcore-rsa-crt, hws-rowhammer-isolation-break, hws-software-controlled-dvfs-faults, hws-boot-glitch-targets]
prerequisites: [fault-countermeasures-in-software]
merged_from: []
---

Interviews for secure-hardware design, smart-card evaluation and embedded security roles ask about fault attacks in a predictable order. They start with why a chip computes wrongly when its clock or supply is disturbed, ask how an attacker turns one wrong value into a key or a bypassed check, move to Rowhammer and to faults caused from software, and end with how a designer evaluates a defence and what each countermeasure costs. This chapter collects thirty-three questions on Part XIII of the course in that order. Each question comes first and its full answer sits in a box underneath, so you can work on paper before you compare. Every answer links to the chapter that teaches the idea in depth.

Three short Python programs compute the numbers that need more than a line of arithmetic. All faults in them are simulated on toy keys and toy designs, and no real device is attacked. Published numbers are the authors' own measurements and are stated as such. Within each group the questions grow harder, and the last one is a whiteboard design that draws on all of them.

**Prerequisites:** Part XIII of this series, ending with [fault countermeasures in software](/fault-countermeasures-in-software).

## Why faults happen and how they are injected {#injection}

The first three questions connect the physics of a clocked circuit to the injection techniques. Most fault attacks on processors come down to a register that samples its input too early, so an interviewer expects you to set up the timing inequality without notes.

### Question 1. Why does one short clock cycle corrupt a register? {#setup-slack}

A register-to-register path has a clock-to-Q delay of 0.4 ns, a longest logic delay of 6.8 ns and a setup time of 0.3 ns, and the chip is clocked at 100 MHz. What is the slack, and what is the highest clock frequency at which the path still works? An attacker who controls the clock pin shortens one cycle to 7.0 ns. What does the capturing register latch in that cycle? Finally, why does slowing the clock always cure a setup violation but never a hold violation?

> [!SOLUTION] Show solution
>
> 1. Data launched at one rising edge must be stable one setup time before the next edge ([the timing budget of a path](/why-faults-happen-timing-violations#timing-budget)):
>
>    $$
>    \begin{aligned}
>    T &\ge t_{cq} + t_{\max} + t_{su}\\
>    &= 0.4 + 6.8 + 0.3 = 7.5\ \text{ns}.
>    \end{aligned}
>    $$
>
>    At 100 MHz the period is 10 ns, so the slack is $10 - 7.5 = 2.5$ ns. The highest safe frequency is $1/(7.5\ \text{ns}) \approx 133.3$ MHz.
> 2. In the glitched cycle the capture edge arrives 7.0 ns after the launch edge, so the data must be stable by $7.0 - 0.3 = 6.7$ ns. The slowest bit settles at $0.4 + 6.8 = 7.2$ ns, which is 0.5 ns too late (Figure 1).
> 3. Only the bits at the ends of the longest paths miss the deadline, for example the high bits of a sum whose carry ripples through every lower bit. A late bit usually keeps the value the register held before, or goes metastable and settles either way ([what a register latches](/why-faults-happen-timing-violations#violated-setup)). The faulty value therefore depends on the operands and on the old register contents, so it is often neither a clean bit flip nor a random word.
> 4. The hold constraint is $t_{cq} + t_{\min} \ge t_h + \delta$, where $\delta$ is the clock skew. The period does not appear in it, so a hold violation fails at every frequency, while a setup violation disappears once $T$ is long enough again. Clock and voltage glitches work on the setup side, because the attacker can shorten $T$ or lengthen the delays.
> 5. An interviewer often follows up with the guardband. The 2.5 ns of slack is what the attacker must use up, and designers size it at the slow corner of voltage, temperature and process. More margin makes faults harder, and no fixed margin stops a glitch that can be made arbitrarily short.

![Two time lines of the same path. In the normal 10 ns cycle the bars for clock-to-Q, logic and setup end at 7.5 ns and leave 2.5 ns of slack. In the glitched cycle the capture edge comes at 7.0 ns, but the data settles only at 7.2 ns.](figures/glitch-budget.svg)
*Figure 1. The path's budget in a normal 10 ns cycle and in a cycle shortened to 7.0 ns. The data settles 0.5 ns after the deadline.*

### Question 2. How deep and how long must a voltage dip be? {#undervolting}

In the alpha-power model the delay of a logic gate is proportional to $V/(V - V_{th})^{\alpha}$, and every delay of a path scales by the same factor. Take $V_{th} = 0.35$ V, $\alpha = 1.3$ and a nominal supply of 1.0 V, at which a path uses 9.0 ns of a 10 ns clock period. Does the path still fit at 0.90 V? What is the highest safe clock frequency at 0.80 V? A short glitch dips the supply to 0.80 V for part of one cycle. How long must the dip overlap that cycle to cause a fault, and why can a brown-out detector that samples the supply miss it?

> [!SOLUTION] Show solution
>
> 1. The delay factor relative to 1.0 V is ([lower voltage, slower logic](/why-faults-happen-timing-violations#voltage-delay))
>
>    $$
>    s(V) = \frac{V/(V - 0.35)^{1.3}}{1.0/0.65^{1.3}}.
>    $$
>
>    At 0.90 V it is 1.118, so the path needs $9.0 \times 1.118 = 10.06$ ns and misses the 10 ns deadline. Solving $9.0\, s(V) = 10$ numerically shows that the path fails below about 0.905 V.
> 2. At 0.80 V the factor is 1.290, so the path needs 11.61 ns and the highest safe frequency is $1/(11.61\ \text{ns}) \approx 86.1$ MHz.
> 3. A dip that overlaps the cycle for $L$ ns slows the path only during the overlap. The path makes progress at rate $1/s$ during the dip and at full rate otherwise, so it finishes in time if $(T - L) + L/s \ge d$, with $T = 10$ ns and $d = 9$ ns ([voltage glitches](/why-faults-happen-timing-violations#voltage-glitch)). It fails when
>
>    $$
>    \begin{aligned}
>    L\left(1 - \frac{1}{s}\right) &> T - d = 1\ \text{ns},\\
>    L &> \frac{1}{1 - 1/1.290}\\
>    &= 4.44\ \text{ns}.
>    \end{aligned}
>    $$
>
> 4. The attacker therefore searches a window a few nanoseconds wide in one chosen cycle, which is why published campaigns sweep the glitch's depth, width and offset over a grid.
> 5. A brown-out detector that reads the supply at intervals sees nothing between its samples. Saß, Mitev and Sadeghi (USENIX Security 2023) beat such a detector by splitting one wide glitch, which it caught, into two narrow ones that fell between its samples. A continuous comparator closes the gap at the price of more power, which is why low-power chips often sample. A replica of the critical path that is slightly slower than the real one measures the effect itself and warns before the real path fails.

### Question 3. Which injection technique would you choose, and what can it do? {#techniques}

Compare clock glitches, voltage glitches, electromagnetic (EM) pulses and lasers by temporal precision, spatial precision, the access they need and their cost. Which of them can defeat a design that computes everything twice on two copies of the circuit? Then put numbers on two of them. An EM probe couples to a loop of the chip's power grid with a mutual inductance of 0.5 nH, and its current rises by 3 A in 1.5 ns: what voltage does the loop see? A 1064 nm laser is focused through an objective with a numerical aperture of 0.6: about how large is the smallest spot?

> [!SOLUTION] Show solution
>
> 1. Clock and voltage glitches are global: the stress reaches every register, so the attacker aims only with timing. Their temporal precision is high, their spatial precision low, their cost low, and they need the clock pin or the supply line. They leave the package closed, which makes them non-invasive.
> 2. An EM pulse is local. It acts on the transistors under the probe, often through a closed package, with high temporal and medium spatial precision. A laser has the best precision in both, micrometres and nanoseconds, needs the package opened (semi-invasive), and costs the most. Breier and Hou (IEEE Access 2022) estimate a working EM setup at about 30,000 USD and a laser setup at about 100,000 USD ([comparing the techniques](/em-laser-and-other-injection-techniques#comparison)).
> 3. By Faraday's law the loop sees ([electromagnetic fault injection](/em-laser-and-other-injection-techniques#emfi))
>
>    $$
>    \begin{aligned}
>    V = M\frac{dI}{dt} &= 0.5\ \text{nH} \times \frac{3\ \text{A}}{1.5\ \text{ns}}\\
>    &= 1.0\ \text{V},
>    \end{aligned}
>    $$
>
>    roughly the whole supply of a modern logic core, and with the opposite sign when the current falls.
> 4. The smallest spot is about $d \approx 1.22\lambda/\mathrm{NA} = 1.22 \times 1.064/0.6 = 2.16$ µm ([light](/em-laser-and-other-injection-techniques#optical)). Infrared at 1064 nm passes through silicon, so it is shone through the back of the die, where no metal blocks it.
> 5. Lasers and EM pulses can also force a bit to 0 or 1 (set and reset) and can damage a cell into a stuck-at fault, which glitches rarely do. Duplication assumes one fault cannot hit both copies. A local technique can: Selmke, Heyszl and Sigl (FDTC 2016) broke a duplicated AES with two laser spots fired at once, one on each copy. A global glitch that hits both copies in the same cycle is the other common-mode route, which [Question 29](#lockstep) returns to.

<Quiz id="q1" />

## Fault models {#models}

A fault model is the assumption that every attack and every countermeasure rests on. These questions check that you can write one precisely and know what happens when the real fault falls outside it.

### Question 4. Name the stages and write the model {#vocabulary}

A clock glitch makes a register latch one wrong bit. Explain the difference between the perturbation, the fault, the error and the failure in this event, and when a fault is ineffective. Why can an ineffective fault still leak information? Then write the four-parameter fault model (location, timing, multiplicity, effect) for two cases: a laser shot that forces bit 3 of a protection register to 1 during the boot-time write, and a voltage glitch that makes one conditional branch have no effect.

> [!SOLUTION] Show solution
>
> 1. The perturbation is the physical stress: the shortened cycle. The fault is the flip-flop that captured a wrong bit. It becomes an error when state the program uses is wrong, for example when a later instruction reads that register, and a failure when the wrong behaviour is visible from outside, such as a wrong ciphertext or a skipped check. This is the dependability taxonomy of Avizienis, Laprie, Randell and Landwehr (IEEE TDSC 2004) with the stress added in front ([fault vocabulary](/why-faults-happen-timing-violations#vocabulary)).
> 2. A fault is ineffective when it changes nothing the attacker observes: the bit is overwritten before use, sits where nothing reads it, or already held the value the fault forces. Whether a set fault is effective depends on the bit it hits, so "the output stayed correct" reveals that the bit was already 1. Statistical ineffective fault attacks (SIFA, Dobraunig et al., TCHES 2018) recover AES keys from correct outputs alone.
> 3. Faults also differ in duration. A transient fault lasts until the cell is written again, a permanent one survives every write, and a semi-permanent fault, such as one caused by focused X-rays, lasts until the chip is heated.
> 4. The laser case is (bit 3 of the protection register, the cycle of the boot-time write and then until the next reset, one bit in one event, set). A set changes nothing when the written bit is already 1, so its effect depends on the value ([bit-level effects](/fault-models#bit-effects)).
> 5. The glitch case is (the branch instruction as fetched or decoded, one chosen cycle, one event, instruction skip). The skip is an instruction-level model. Several register-level mechanisms produce it, such as a wrong program counter, a stale fetch or a cleared valid bit, and the model stays silent on which ([four parameters](/fault-models#parameters)).
> 6. A good answer adds why the level matters. A software countermeasure is reasoned about at the instruction level, but whether its model is realistic is decided at the register and netlist level, where effects such as a result that reaches a later instruction through forwarding and never reaches the register file have no instruction-level name.

### Question 5. Which single bit separates denied from granted? {#branch-flip}

A PIN check on RV32 runs four instructions: `addi a2, zero, 0` (granted = 0), `sub t0, a0, a1`, `bne t0, zero, 8` (skip the grant when the PIN is wrong) and `addi a2, zero, 1` (granted = 1). The branch encodes as 0x29463 and the first instruction as 0x613 in hexadecimal. Which single bit flip of the branch lets every wrong PIN in? Which single bit flip of the first instruction does the same? What happens if a flip lands in bit 0 or bit 1 of an instruction, and what lesson does a designer take from the second case?

> [!SOLUTION] Show solution
>
> 1. A branch is B-type: bits 14 to 12 hold funct3, which is 001 for `bne` and 000 for `beq`. Flipping bit 12 gives 0x28463, which is `beq t0, zero, 8`. With a wrong PIN, $t_0 \ne 0$, the inverted branch is not taken, and the grant runs ([how an instruction gets skipped](/fault-models#instruction-skip)).
> 2. `addi` is I-type, with its 12-bit immediate in bits 31 to 20. Flipping bit 20 gives 0x100613, which is `addi a2, zero, 1`. The variable says "granted" from the start, and a wrong PIN that correctly takes the branch still gets in. The check itself ran correctly.
> 3. A 32-bit RISC-V instruction has 11 in bits 1 and 0. A flip there makes the word the start of a 16-bit compressed instruction, so the fetch unit decodes the 32 bits as two unrelated parcels and the branch disappears or traps. A trap lets the wrong PIN in if the handler returns to the next instruction.
> 4. The lesson from step 2 is that "denied" and "granted" must not differ in one bit. Hardened code uses constants far apart in Hamming distance and tests both values exactly ([Question 31](#hardened)).
> 5. A flip in the destination field of the first `addi` writes 0 to another register and leaves `a2` with its old contents. Seen from `a2` that is a skip, although the instruction executed, which is why an instruction-level model can predict the outcome and still say nothing about the cause.

### Question 6. How fast does the fault space grow, and why does one fault look like many? {#fault-space}

An evaluator wants to flip every bit of every instruction word of a 120-instruction routine, one flip per run. How many runs is that, and how many runs would every pair of flips need? Why do most evaluations assume a single fault, and why is that assumption risky? Explain also how a single fault can show up as a multi-bit corruption in an architectural register.

> [!SOLUTION] Show solution
>
> 1. Single flips: $120 \times 32 = 3840$ runs. Unordered pairs ([single and multiple faults](/fault-models#multiplicity)):
>
>    $$
>    \begin{aligned}
>    \binom{3840}{2} &= \frac{3840 \times 3839}{2}\\
>    &= 7\,370\,880,
>    \end{aligned}
>    $$
>
>    which is 1919.5 times as many, before the timing of each fault is varied.
> 2. That growth is the practical reason for the single-fault assumption, and it is why the assumption belongs in the threat model. Glitch generators can repeat a glitch on consecutive cycles, one EM pulse can skip several consecutive instructions (Elmohr, Liao and Gebotys, ISQED 2020), and [Question 24](#multi-glitch) shows a published attack that needed four faults in one run.
> 3. Multiplicity counts events. One event that corrupts a whole word is still a single fault; two glitches in one run are a multiple fault. Keep the two meanings apart when you read a paper.
> 4. One wrong bit upstream can look like many downstream. A flip in an operand of an address computation makes a load fetch a different word, so the destination register can be wrong in any number of bits. Quénéhervé et al. (Euromicro DSD 2024) saw multi-bit PMP corruptions on the CVA6 core. Adding Hamming-code filters, which correct single-bit flips in the decode-stage registers, cut the corrupted configurations by 68%, so most of the multi-bit effects began as one flipped bit upstream.
> 5. Multiplicity decides which defence works. Duplicating a branch removes every single-skip bypass, but a fault that zeroes the result of the subtraction satisfies both copies, because they test the same register.

<Quiz id="q2" />

## Differential fault analysis on AES {#dfa}

Differential fault analysis (DFA) compares a correct and a faulty ciphertext of the same input. Interviewers expect you to follow a byte fault through the last rounds and to count key guesses.

### Question 7. Where does a round-9 byte fault show up? {#dfa-spread}

A fault changes byte 7 of the AES-128 state at the start of round 9, before its SubBytes, by an unknown amount. Bytes are numbered column by column, so byte $i$ sits in row $i \bmod 4$ and column $\lfloor i/4 \rfloor$. Which bytes of the ciphertext differ between the correct and the faulty run, and which pattern of differences must the attacker test at the input of the last SubBytes?

> [!SOLUTION] Show solution
>
> 1. Byte 7 sits in row $7 \bmod 4 = 3$ and column $\lfloor 7/4 \rfloor = 1$. SubBytes keeps the difference in that byte, now some unknown non-zero $\delta$ ([how a byte fault spreads](/differential-fault-analysis-on-aes#propagation)).
> 2. ShiftRows moves row 3 left by three positions, so the byte goes to column $(1 - 3) \bmod 4 = 2$, still in row 3.
> 3. MixColumns multiplies column 2 by its matrix, whose rows are $(2, 3, 1, 1)$, $(1, 2, 3, 1)$, $(1, 1, 2, 3)$ and $(3, 1, 1, 2)$. The input difference $(0, 0, 0, \delta)$ becomes $\delta$ times the last column of the matrix:
>
>    $$
>    \begin{aligned}
>    (\Delta_{r=0}, \Delta_{r=1}) &= (\delta, \delta),\\
>    (\Delta_{r=2}, \Delta_{r=3}) &= (3\delta, 2\delta),
>    \end{aligned}
>    $$
>
>    with multiplication in $\mathrm{GF}(2^8)$. AddRoundKey leaves differences unchanged.
> 4. Round 10 applies SubBytes, which turns each of the four differences into a new unknown value, and ShiftRows, which moves row $r$ of column 2 to column $(2 - r) \bmod 4$. The changed ciphertext bytes are therefore 8 (row 0, column 2), 5 (row 1, column 1), 2 (row 2, column 0) and 15 (row 3, column 3), and the other twelve bytes are equal (Figure 2).
> 5. The attacker tests guesses of the four key bytes at those positions against the pattern $(\delta, \delta, 3\delta, 2\delta)$ for some $\delta$. If the row of the fault is unknown, all four columns of the matrix are possible patterns.

![Three four-by-four grids of AES state bytes. In the first, byte 7 is marked as faulted. In the second, after round 9's MixColumns, all four bytes of column 2 differ. In the third, the ciphertext, bytes 2, 5, 8 and 15 differ.](figures/dfa-spread.svg)
*Figure 2. A byte fault in round 9 changes exactly four ciphertext bytes, one per row, all coming from one column of the last MixColumns.*

### Question 8. Recover one key byte from two faulty pairs {#dfa-byte}

In the last AES round each ciphertext byte has the form $c = S(x) \oplus k$, with $S$ the S-box and $k$ a byte of the last round key. A fault flips bit 0 of $x$, so the faulty run gives $c^* = S(x \oplus 1) \oplus k$. Write the test that decides whether a guess $g$ for $k$ is consistent with a pair $(c, c^*)$. How many guesses survive one pair, why can one pair never leave fewer than two, and how many pairs pin down the byte?

> [!SOLUTION] Show solution
>
> 1. Keep $g$ if $S^{-1}(c \oplus g) \oplus S^{-1}(c^* \oplus g) = 1$, the known fault. For the right guess the two terms are $x$ and $x \oplus 1$, so it always passes ([the idea of DFA](/differential-fault-analysis-on-aes#principle)).
> 2. If $g$ passes, so does $g \oplus c \oplus c^*$, because that guess swaps the two terms. Guesses therefore come in pairs, and for any input and output difference the AES S-box allows at most two such pairs, so a real fault leaves 2 or 4 guesses. A pair that leaves none shows that the fault did not follow the model.
> 3. The program builds the S-box from its definition, checks two entries against the standard, and runs the test on two runs with the secret byte 0x2b:
>
>    ```python id="dfa-byte-prog"
>    # The DFA test on one byte of the last AES round. A correct run gives c = S(x) ^ k,
>    # a run whose fault flips bit 0 of x gives c* = S(x ^ 1) ^ k. A key guess g survives
>    # a pair if undoing the S-box under g reproduces the fault. No randomness is used.
>    rol = lambda b, n: ((b << n) | (b >> (8 - n))) & 0xFF
>    S, p, q = [0x63] * 256, 1, 1          # the AES S-box from its definition
>    while True:
>        p ^= ((p << 1) ^ (0x1B if p & 0x80 else 0)) & 0xFF        # p = 3 * p
>        q ^= q << 1; q ^= q << 2; q ^= q << 4; q &= 0xFF          # q = q / 3
>        q ^= 0x09 if q & 0x80 else 0
>        S[p] = q ^ rol(q, 1) ^ rol(q, 2) ^ rol(q, 3) ^ rol(q, 4) ^ 0x63
>        if p == 1:
>            break
>    SI = [S.index(v) for v in range(256)]                         # the inverse S-box
>    print(f"S(0x00) = {S[0]:#04x}, S(0x53) = {S[0x53]:#04x}")
>
>    K = 0x2B                              # the secret last-round key byte
>    alive = set(range(256))
>    for x in (0x71, 0xE4):                # the state byte in two runs
>        c, cf = S[x] ^ K, S[x ^ 1] ^ K
>        keep = {g for g in range(256) if SI[c ^ g] ^ SI[cf ^ g] == 1}
>        alive &= keep
>        show = lambda s: " ".join(f"{g:#04x}" for g in sorted(s))
>        print(f"x = {x:#04x}: c = {c:#04x}, c* = {cf:#04x}, c ^ c* = {c ^ cf:#04x}")
>        print(f"  this pair keeps {show(keep)}; all pairs keep {show(alive)}")
>    ```
>
>    ```text id="dfa-byte-out" output-of="dfa_byte"
>    S(0x00) = 0x63, S(0x53) = 0xed
>    x = 0x71: c = 0x88, c* = 0x7a, c ^ c* = 0xf2
>      this pair keeps 0x2b 0xd9; all pairs keep 0x2b 0xd9
>    x = 0xe4: c = 0x42, c* = 0xf2, c ^ c* = 0xb0
>      this pair keeps 0x2b 0x9b; all pairs keep 0x2b
>    ```
>
> 4. The first pair keeps 0x2b and its partner $\mathtt{0x2b} \oplus \mathtt{0xf2} = \mathtt{0xd9}$; the second keeps 0x2b and $\mathtt{0x2b} \oplus \mathtt{0xb0} = \mathtt{0x9b}$. Two pairs with different partners leave only the key byte. The attacker needed neither the plaintext nor the value of $x$.

### Question 9. How many faulty ciphertexts does AES-128 need? {#dfa-count}

Piret and Quisquater's attack tests the four key bytes behind one column of the last MixColumns against a single-byte pattern such as $(2\delta, \delta, \delta, 3\delta)$ for an unknown non-zero $\delta$. How many of the $2^{32}$ guesses survive one faulty pair, and how many wrong guesses survive two? How many faulty ciphertexts recover the whole key when the faults strike at the start of round 9, and how many when they strike at the start of round 8? How does the single-fault attack of Tunstall, Mukhopadhyay and Ali get by with one?

> [!SOLUTION] Show solution
>
> 1. A wrong guess gives four differences that behave like random bytes, which match one of the 255 allowed patterns with probability $255/2^{32}$. About $2^{32} \times 255/2^{32} = 255 \approx 2^8$ guesses survive one pair ([filtering round key 10](/differential-fault-analysis-on-aes#filtering)).
> 2. A second pair with an independent fault value is an independent filter, so the expected number of wrong survivors is
>
>    $$
>    2^{32} \left(\frac{255}{2^{32}}\right)^2 \approx 1.5 \times 10^{-5},
>    $$
>
>    and only the right guess is left. If the row of the fault is unknown, four patterns are possible and about four times as many guesses survive one pair. The attacker never loops over $2^{32}$ guesses: per byte it tabulates which guesses give which difference, then combines the tables for each $\delta$.
> 3. One column reaches four key bytes, so round-9 faults need two pairs per column, 8 faulty ciphertexts in all, sorted by which four ciphertext bytes changed. The AES-128 key schedule runs backwards, so round key 10 gives the key ([from round key 10 to the key](/differential-fault-analysis-on-aes#whole-key)).
> 4. A byte fault at the start of round 8 fills one column after round 8's MixColumns, and round 9's ShiftRows hands each column one faulty byte. One pair filters all four columns at once, each to about $2^8$, so about $2^{32}$ candidates remain, and a second pair leaves one. Piret and Quisquater (CHES 2003) reported AES-128 broken with 2 faulty ciphertexts this way ([one fault in round 8](/differential-fault-analysis-on-aes#round-eight)).
> 5. Tunstall, Mukhopadhyay and Ali (WISTP 2011) add a second filter. The four differences leaving round 8's MixColumns, which are the input of round 9, came from one byte, so they must have the single-byte pattern $(2f, f, f, 3f)$ for one non-zero $f$. Each of the $2^{32}$ candidates for round key 10 gives round key 9, and undoing round 9 under it tests that pattern, which a wrong candidate passes with probability $255/2^{32}$. About $2^8$ candidates survive, and one known plaintext picks the key among them.

### Question 10. Does computing twice stop DFA, and what does it cost? {#dfa-defence}

A smart-card designer proposes to encrypt every block twice and release the ciphertext only when both results agree. What does this stop, what does it cost, and how can an attacker still get faulty ciphertexts out? Estimate how much more work the attacker needs if faults are random byte faults at a fixed round and must hit both computations identically. What is infective computation, and why must its masking be random?

> [!SOLUTION] Show solution
>
> 1. Every round of AES is invertible, so any fault in one computation changes its ciphertext, and the comparison catches it. The cost is about twice the time on one circuit (temporal redundancy) or twice the area on two copies (spatial). Decrypting the result and comparing with the plaintext catches the same faults and can use different hardware ([what stops DFA](/differential-fault-analysis-on-aes#countermeasures)).
> 2. Random byte faults at a fixed round take $16 \times 255 = 4080$ values. Two independent faults coincide with probability $1/4080 \approx 0.000245$, so the attacker needs about 4080 times as many encryptions. That raises the cost without stopping the attack.
> 3. Real faults are often repeatable: the same laser spot and timing, or a glitch on the same slow path, gives the same effect in both runs, and temporal duplication on one circuit is the most exposed. Two simultaneous laser spots defeat spatial duplication ([Question 3](#techniques)). A fault in the input before both copies start gives two equal wrong results. In software, the comparison is a branch that one skip can remove.
> 4. Infective computation always releases an output. On a mismatch it mixes the faulty state with fresh randomness, so the released value is unrelated to the fault and no comparison branch exists to skip. A fixed, deterministic infection fails because the attacker applies the same public function to each guess's prediction and filters as before (Lomné, Roche and Thillard, FDTC 2012). A complete infective scheme must also cover the round counter and every output byte; published schemes fell to faults in parts they left out ([infective computation](/fault-countermeasures-in-software#infection)).
> 5. An evaluator reports, for each fault model, the fraction of faults detected, released unchanged and released faulty. The last number is what DFA feeds on, and it must be measured for repeated and multiple faults as well.

<Quiz id="q3" />

## Faults on public-key code {#public-key}

Public-key code is more fragile than a block cipher: one faulty signature can give away the whole key. These questions use a toy RSA key small enough to check by hand.

### Question 11. Factor a modulus from one faulty signature {#bellcore}

A device signs with RSA using the Chinese remainder theorem (CRT). Its toy key is $p = 47$, $q = 59$, $e = 17$, and it signs the padded message $m = 100$. A glitch flips bit 1 of the half-signature $s_p$ computed modulo $p$. Show how an attacker who knows $m$ and sees only the faulty signature factors $N$, and recover the private exponent.

> [!SOLUTION] Show solution
>
> 1. The key gives $N = 2773$, $d = 17^{-1} \bmod 2668 = 157$, the CRT exponents $d_p = 157 \bmod 46 = 19$ and $d_q = 157 \bmod 58 = 41$, and $q^{-1} \bmod p = 4$. The device computes $s_p = m^{d_p} \bmod p$ and $s_q = m^{d_q} \bmod q$ and recombines with Garner's formula, $s = s_q + q\,(q^{-1}(s_p - s_q) \bmod p)$ ([one faulty signature](/fault-attacks-on-rsa-and-ecc#bellcore)).
> 2. The program signs, injects the fault, and applies Lenstra's gcd. It also tries the same one-bit fault at other places, which [Question 12](#crt-checks) uses:
>
>    ```python id="bellcore-prog"
>    # RSA-CRT signing on a toy key with one simulated fault, and Lenstra's gcd.
>    from math import gcd
>    p, q, e, m = 47, 59, 17, 100
>    N, d = p * q, pow(e, -1, (p - 1) * (q - 1))
>    dp, dq, qinv = d % (p - 1), d % (q - 1), pow(q, -1, p)
>
>    def sign(flip=None):                  # flip = (where, bit): one bit of one value
>        f = lambda w, v: v ^ (1 << flip[1]) if flip and flip[0] == w else v
>        mm = f("m", m)                    # the message before the split into halves
>        sp, sq = f("s_p", pow(f("m_p", mm), dp, p)), f("s_q", pow(mm, dq, q))
>        h = f("h", qinv * (sp - sq) % p)
>        return f("s", sq + h * q)
>
>    s = sign()
>    print(f"N = {N}, d = {d}, dp = {dp}, dq = {dq}, qinv = {qinv}")
>    print(f"correct s = {s}, s^e mod N = {pow(s, e, N)}")
>    for where in ("m", "m_p", "s_p", "s_q", "h", "s"):
>        sf = sign((where, 1))             # flip bit 1 of that value
>        g = gcd((pow(sf, e, N) - m) % N, N)
>        print(f"fault in {where:3}: s' = {sf:4}, gcd(s'^e - m, N) = {g:4},"
>              f" gcd(s - s', N) = {gcd(s - sf, N):4}, released after check: {pow(sf, e, N) == m}")
>    ```
>
>    ```text id="bellcore-out" output-of="bellcore_q"
>    N = 2773, d = 157, dp = 19, dq = 41, qinv = 4
>    correct s = 1605, s^e mod N = 100
>    fault in m  : s' =  309, gcd(s'^e - m, N) =    1, gcd(s - s', N) =    1, released after check: False
>    fault in m_p: s' =  779, gcd(s'^e - m, N) =   59, gcd(s - s', N) =   59, released after check: False
>    fault in s_p: s' = 1133, gcd(s'^e - m, N) =   59, gcd(s - s', N) =   59, released after check: False
>    fault in s_q: s' = 1135, gcd(s'^e - m, N) =   47, gcd(s - s', N) =   47, released after check: False
>    fault in h  : s' = 1487, gcd(s'^e - m, N) =   59, gcd(s - s', N) =   59, released after check: False
>    fault in s  : s' = 1607, gcd(s'^e - m, N) =    1, gcd(s - s', N) =    1, released after check: False
>    ```
>
> 3. The faulty signature $s' = 1133$ is still right modulo $q$ and wrong modulo $p$. Raising it to $e$ gives $m$ modulo $q$ only: $1133^{17} \bmod 2773 = 2106$, and $2106 - 100 = 2006 = 34 \times 59$. So
>
>    $$
>    \gcd(2006,\ 2773) = 59 = q.
>    $$
>
> 4. Dividing gives $p = 2773/59 = 47$, and $d = 17^{-1} \bmod (46 \times 58) = 157$, the whole private key. Boneh, DeMillo and Lipton (EUROCRYPT 1997) used a correct and a faulty signature of the same message, $\gcd(s - s', N)$; Lenstra observed that one faulty signature suffices when $m$ is known, as it is with deterministic padding.

### Question 12. Which faults leak, and what do the checks cost? {#crt-checks}

Use the program's table from [Question 11](#bellcore). Which fault locations reveal a factor, and why does a fault inside the recombination still leak? A designer adds a check with the public exponent before release. What does it cost for a 2048-bit key with $e = 65537$? Shamir's countermeasure computes the halves modulo $pt$ and $qt$ for a small random prime $t$ and compares them modulo $t$. What does it miss, how did Aumüller and co-authors repair it, and what does a 64-bit $t$ cost?

> [!SOLUTION] Show solution
>
> 1. From the output: a fault in the message before the split, or in the finished signature, gives gcd 1, because the result is wrong modulo both primes. A fault in anything used by one half only (the message as the $p$ half reads it, $s_p$, or $h$) gives $q = 59$, and a fault in $s_q$ gives $p = 47$ ([which faults reveal a factor](/fault-attacks-on-rsa-and-ecc#fault-locations)).
> 2. The recombination $s = s_q + h\,q$ is $s_q$ modulo $q$ whatever $h$ is, so any fault in computing $h$, including in the stored $q^{-1} \bmod p$, leaves $s'$ right modulo $q$ and factors $N$.
> 3. The last column shows that a check $s'^e \bmod N = m$ refuses every faulty signature. With $e = 65537 = 2^{16} + 1$ it costs 17 full-size multiplications. A 2048-bit CRT signature runs two exponentiations with 1024-bit exponents, about 1536 half-size multiplications each, and a half-size multiplication costs about a quarter of a full one:
>
>    $$
>    2 \times \frac{1536}{4} = 768,\qquad \frac{17}{768} \approx 2.2\%.
>    $$
>
>    The check needs $e$, which a CRT private key does not always store ([checking before release](/fault-attacks-on-rsa-and-ecc#verify)).
> 4. Shamir's check runs before the recombination, so a fault in $h$ passes it. Aumüller, Bier, Fischer, Hofreiter and Seifert (CHES 2002) check after recombining that $s \equiv s_{pt} \pmod p$ and $s \equiv s_{qt} \pmod q$, and compare the halves modulo $t$ with two small exponentiations that use only the CRT key.
> 5. With a 64-bit $t$ each half works on 1088-bit numbers and a 1088-bit exponent instead of 1024-bit ones. Each multiplication grows as the square of the length and the number of multiplications grows with the exponent, so an exponentiation grows about as the cube, and each half costs $(1088/1024)^3 \approx 1.20$ times as much, about 20% more ([Shamir's check](/fault-attacks-on-rsa-and-ecc#shamir)).
> 6. Every check is code. A second fault that skips the final comparison releases the faulty signature, and Rauzy and Guilley (FDTC 2014) showed that resisting $n$ faults needs the checks repeated so that $n$ faults cannot skip them all. Infective computation, which spreads a detected error over the output, removes the branch.

### Question 13. What does a safe-error attack read? {#safe-error}

An RSA implementation uses square-and-multiply-always: at each step of the exponent it squares and then multiplies, and for a 0 bit it throws the product away, so a power trace shows the same pattern for every bit. The attacker can fault the multiplication of one chosen step per run and sees only whether the output was correct. How many runs read a 12-bit exponent whose leading bit is known to be 1? Why does checking the signature before release not help? How do the Montgomery ladder and exponent blinding change the picture, and what does blinding a 2048-bit exponent with a 64-bit random factor cost?

> [!SOLUTION] Show solution
>
> 1. In run $i$ the attacker faults the multiplication of step $i$. If the bit is 1 the product is used and the output is wrong or refused; if it is 0 the product is discarded and the output is correct. One run per unknown bit gives $12 - 1 = 11$ runs ([safe-error attacks](/fault-attacks-on-rsa-and-ecc#safe-error)).
> 2. The attacker never looks at a faulty value. A refusal and a correct answer are already different observations, so a check before output still leaks one bit per run. Yen, Kim, Lim and Moon (ICISC 2001) described this computational safe error; Yen and Joye's earlier memory safe error faults a register that is overwritten before use for one key-bit value and used for the other.
> 3. The Montgomery ladder has no dummy operation: both registers feed the next step, so a fault anywhere spreads to the output. The one exception is the squaring in the last step, whose result goes into a register that is discarded. Checking the ladder's invariant $R_1 = R_0 \cdot m$ before release closes that gap.
> 4. Exponent blinding signs with $d + k\,\varphi(N)$ for a fresh random $k$, which gives the same signature with different exponent bits in every run, so bits read from different runs no longer belong to one number. A 64-bit $k$ lengthens the exponent by $64/2048 \approx 3.1\%$.
> 5. Infection alone does not stop a computational safe error, because a fault in a dummy operation produces no detected error to infect. It has to be combined with a regular algorithm and blinding.

### Question 14. Why must an elliptic-curve device validate points? {#invalid-curve}

A device holds the private key $d = 29$ for the toy curve $y^2 = x^3 + x + 4$ over $\mathbb{F}_{97}$, whose 89 points form a group of prime order with base point $G = (0, 2)$, and it returns $dP$ for a point $P$. A fault flips bit 2 of the $y$ coordinate while $G$ is loaded. On which curve does the device then compute, and what does the attacker learn? A second fault flips bit 5 of the $x$ coordinate instead. How do the two results give the key, and which checks stop the attack at what cost?

> [!SOLUTION] Show solution
>
> 1. The addition formulas use $a$ but never $b$, so a point that is off the curve is processed on the curve through it, $b' = y^2 - x^3 - ax$ ([invalid points](/fault-attacks-on-rsa-and-ecc#invalid-curve)).
> 2. The fault gives $P' = (0, 6)$, so $b' = 36$. On $y^2 = x^3 + x + 36$ the point has order 15, and the device outputs $29 P' = (0, 91)$. The attacker computes $b'$ from the output as well, tries $jP'$ for $j < 15$, and finds $d \equiv 14 \pmod{15}$.
> 3. The second fault gives $P' = (32, 2)$ on the curve with $b' = 87$, where its order is 16, and the output gives $d \equiv 13 \pmod{16}$.
> 4. 15 and 16 are coprime, so the Chinese remainder theorem gives $d$ modulo 240, which exceeds the group order 89: $d = 29$. The attacker made at most $15 + 16 = 31$ trials; the size of the real group never entered. On a 256-bit curve the same steps run with Pohlig-Hellman over the small factors of each faulty curve's order. Biehl, Meyer and Müller (CRYPTO 2000) introduced these attacks.
> 5. Defences ([point validation](/fault-attacks-on-rsa-and-ecc#ecc-defences)): check that the input satisfies the curve equation and that its coordinates are in range, as NIST SP 800-56A requires for public keys, at the cost of a few field multiplications. Check the output too, because a fault can strike after the input check: $91^2 \bmod 97 = 36$ while $0^3 + 0 + 4 = 4$, so $(0, 91)$ is refused. Keep a checksum of the curve constants. An $x$-only ladder on a curve whose quadratic twist also has a large prime-order subgroup, such as Curve25519, leaves invalid inputs nowhere weak to land.

<Quiz id="q4" />

## Rowhammer {#rowhammer}

Rowhammer turns a DRAM reliability problem into a fault an unprivileged program can cause. Expect questions on the activation budget, on why a single flip breaks isolation, and on which defence stops which pattern.

### Question 15. How many activations fit before a refresh? {#refresh-budget}

A DDR4 bank refreshes every row once per 64 ms window, and one bank can be activated at most once per row cycle time, 48 ns in this question. How many activations of the bank fit in one window, and how many does each aggressor get when a program alternates two rows? The most vulnerable LPDDR4 chips of a 2020 study flipped a bit after 4,800 activations of each of the two aggressors. How long does that take, what fraction of the window is it, and what does refreshing twice as often achieve?

> [!SOLUTION] Show solution
>
> 1. The budget is ([activations in one refresh window](/rowhammer-mechanism#refresh-window))
>
>    $$
>    \begin{aligned}
>    N_{\max} &= \frac{t_{REFW}}{t_{RC}} = \frac{64\ \text{ms}}{48\ \text{ns}}\\
>    &\approx 1\,333\,333,
>    \end{aligned}
>    $$
>
>    and alternating two rows gives each about 666,667.
> 2. The 2020 study counts $HC_{first}$ per aggressor, so double-sided hammering needs $2 \times 4{,}800 = 9{,}600$ activations, which take $9{,}600 \times 48\ \text{ns} = 0.4608$ ms, 0.72% of the window. The attacker could reach the threshold about 138.9 times per window ([the threshold keeps falling](/rowhammer-mechanism#threshold-trend)).
> 3. Some papers count total activations, others activations of one aggressor hammered alone, so the same chip's threshold can differ by a factor of two between papers. Check the convention before comparing. For scale, Kim et al.'s weakest DDR3 module in 2014 needed 139,000 activations.
> 4. Refreshing twice as often halves $t_{REFW}$, and the attacker still reaches the threshold about 69.4 times per window. A higher refresh rate costs energy and blocks the bank, so it buys margin only against chips close to the line.

### Question 16. Why is double-sided hammering so much stronger, and what is RowPress? {#rowpress}

Explain single-sided and double-sided hammering. Why does double-sided hammering give far more than twice the flips of single-sided hammering at the same activation budget? Then explain RowPress, and why a defence that counts activations can miss it.

> [!SOLUTION] Show solution
>
> 1. Single-sided hammering activates one neighbour of the victim and a distant row of the same bank to force row conflicts, so half the activations do nothing to the victim. Double-sided hammering alternates the two neighbours, and every activation hits the victim ([single-sided and double-sided](/rowhammer-mechanism#sided)).
> 2. For the same budget the victim receives twice the hits, and the number of flips grows steeply with hits. Kim et al. fitted their error counts with powers between 6.23 and 7.3 of the activation count, so doubling the hits multiplies the flips by $2^{6.23} \approx 75$ to $2^{7.3} \approx 158$. A spread of cell thresholds explains the steepness: the weakest cells decide, and the tail of the distribution is steep.
> 3. RowPress keeps the aggressor row open for a long time instead of opening it often. A row can stay open until the next refresh command, and since a DDR4 controller may postpone up to eight refreshes, for up to $9 \times 7.8\ \mu\text{s} = 70.2\ \mu\text{s}$ ([RowPress](/rowhammer-mechanism#rowpress)).
> 4. Luo et al. (ISCA 2023) reported that the most effective RowPress pattern needed 17.6 times fewer activations on average than the most effective Rowhammer pattern at an on-time of 7.8 µs, and 159.4 times fewer at 70.2 µs. The cells that flip are mostly different from those that flip under Rowhammer, and higher temperature makes RowPress much worse.
> 5. A counter-based defence tuned to an activation threshold sees too few activations to react. The fix the authors evaluated lowers the threshold by the worst RowPress reduction and forces every row to close after a maximum open time.

### Question 17. Why is one flipped page-table bit enough? {#pte-flip}

An unprivileged process has a writable data page whose page-table entry holds physical page number (PPN) 1000. A cell in bit 3 of the PPN is a true cell that loses its charge under hammering. What does the flip do, and how does the attacker turn it into full control of memory? If the attacker sprays page tables over 40% of an 8 GiB machine and a flip lands in a random bit of a random page, what fraction of flips is useful? Finally, why do integrity checks fail against RAMBleed while encryption succeeds?

> [!SOLUTION] Show solution
>
> 1. 1000 is 1111101000 in binary, so bit 3, worth 8, is a 1. The true cell falls to 0, the PPN becomes $1000 - 8 = 992$, and the entry stays valid with its flags unchanged ([why one page-table bit is enough](/rowhammer-consequences#pte)).
> 2. If page 992 holds one of the attacker's own page tables, the writable mapping is now a window onto it. The attacker writes an entry that points anywhere, with the user, read and write bits set, and reads or writes kernel memory, other processes and every page table, while every hardware check passes because the tables say the access is allowed.
> 3. The 8 GiB machine has $2^{33}/2^{12} = 2^{21}$ pages, so a flip in one of the low 21 PPN bits keeps the target inside memory. The flip must land in a sprayed table (probability $f$), in one of those bits ($21/64$), and redirect to another sprayed table (about $f$ again) ([how likely a flip is useful](/rowhammer-consequences#probability)):
>
>    $$
>    P = \frac{21}{64} \times 0.4^2 = 0.0525,
>    $$
>
>    about one flip in 19.0. The spray enters twice, so the probability grows with its square.
> 4. Later attacks made flips deterministic. Templating hammers the attacker's own memory and records reproducible flips, and massaging moves the victim's data onto a templated frame. Flip Feng Shui used memory deduplication across virtual machines and Drammer the Android ION allocator ([templating and massaging](/rowhammer-consequences#massaging)).
> 5. RAMBleed reads bits instead of writing them: whether the attacker's own cell flips depends on the victim's bits in the rows above and below. The victim's data never changes, so a message authentication code over it stays valid. Encryption hides the stored bits, so what the attacker reads says nothing about the secret ([RAMBleed](/rowhammer-consequences#rambleed)).

### Question 18. Why does PARA need a larger probability as thresholds fall? {#para}

PARA refreshes one neighbour of a closing row at random: with probability $p$ it opens one of the two neighbours, each chosen with probability $p/2$. A victim flips after $N = 20{,}000$ activations of its neighbours in one 64 ms window, and PARA runs with $p = 0.002$. What is the probability that PARA misses the victim during those activations, and how many failures does a year of continuous attack expect? Which $p$ gives a yearly failure probability of $10^{-15}$, and what does that cost?

> [!SOLUTION] Show solution
>
> 1. Each closing of an aggressor refreshes the victim with probability $p/2$, independently, so the victim survives $N$ closings unrefreshed with probability ([PARA](/rowhammer-defences#para))
>
>    $$
>    \begin{aligned}
>    q &= \left(1 - \frac{p}{2}\right)^{N} = 0.999^{20\,000}\\
>    &\approx 2.04 \times 10^{-9}.
>    \end{aligned}
>    $$
>
> 2. A year holds $365 \times 24 \times 3600/0.064 = 492\,750\,000$ windows. The expected number of failures is about $Yq \approx 1.01$, so PARA at this setting fails about once a year.
> 3. Solving $Y(1 - p/2)^N = 10^{-15}$ for $p$ gives 0.00545, which the program in [Question 27](#wilson) prints. Since $\ln q \approx -pN/2$, the required $p$ grows as $1/N$: a threshold ten times lower needs a $p$ about ten times higher.
> 4. Each closing triggers an extra activation with probability $p$, so 0.545% of all activations would be PARA's. PARA keeps no state, which is its appeal, but it must know which rows are physically adjacent, which only the DRAM chip knows.

### Question 19. TRR, ECC and DDR5: which defence stops what? {#rh-defences}

A vendor says its DDR4 modules are free of Rowhammer because they have target row refresh (TRR) and SECDED error correction. Evaluate the claim. Then size two defences: a Graphene tracker in the memory controller for a victim threshold of $T_{RH} = 20{,}000$ activations, with $W = 1{,}360{,}000$ activations per bank per window, and a DDR5 PRAC back-off at a count of 128, where the controller may keep serving requests for 180 ns before it must refresh and the row cycle time is 52 ns.

> [!SOLUTION] Show solution
>
> 1. In-DRAM TRR samples a few recently activated rows and refreshes their neighbours during refresh commands. TRRespass (Frigo et al., IEEE S&P 2020) hammered more rows than the sampler holds, with patterns of up to 19 aggressors, and flipped bits on 13 of 42 DDR4 modules. Blacksmith's non-uniform patterns (Jattke et al., IEEE S&P 2022) flipped bits on all 40 modules tested. Half-Double showed that TRR's own refreshes act as activations next to the victim ([target row refresh](/rowhammer-defences#trr), [Half-Double](/rowhammer-defences#half-double)).
> 2. SECDED corrects one flip per 64-bit word and detects two. Three flips have odd parity, like one, so the textbook (72,64) decoder takes them for a single error. For 75.96% of the placements of three flips the syndrome names a real position, and the decoder flips a fourth bit and reports the word corrected ([ECC against Rowhammer](/rowhammer-defences#ecc)). ECCploit (Cojocar et al., IEEE S&P 2019) combined flips one at a time into such undetectable patterns on real ECC servers. ECC costs 12.5% more DRAM and turns many attacks into crashes, which is a slowdown for the attacker and a denial of service for the owner.
> 3. Graphene's Misra-Gries table catches every row whose true count reaches its threshold $T$ when $W/(N_{entry} + 1) < T$. A victim has two aggressors and an attack can straddle a table reset, so $T < T_{RH}/4 + 1$, which gives $T = 5{,}000$ and
>
>    $$
>    N_{entry} + 1 > \frac{1\,360\,000}{5\,000} = 272,
>    $$
>
>    so 272 entries per bank. The table grows as $1/T_{RH}$, which a controller can afford and a DRAM chip cannot ([counting activations](/rowhammer-defences#trackers)).
> 4. With PRAC, a row whose counter reaches 128 raises the alert, and in the following 180 ns it can be activated $\lfloor 180/52 \rfloor = 3$ more times, so its count can reach 131 before the first refresh. A correct design sets the back-off threshold low enough to absorb that margin. Canpolat et al. (DRAMSec 2024) measured PRAC's longer timings at 9.9% average slowdown for current thresholds ([DDR5](/rowhammer-defences#ddr5)).
> 5. The vendor's claim rests on an assumption about attack patterns. The defences that last rest on numbers a vendor can measure and guarantee: a threshold and a blast radius.

<Quiz id="q5" />

## Faults from software and against isolation {#isolation}

The next questions follow faults into trusted execution environments, memory protection and boot code, where one corrupted write or skipped branch decides who may access what.

### Question 20. Why can software undervolt an enclave, and how is DVFS locked down? {#dvfs}

A toy core's critical path takes 400 ps at 1.0 V and its control path, whose failure crashes the core, takes 340 ps. Both scale with the alpha-power factor of [Question 2](#undervolting). Through dynamic voltage and frequency scaling (DVFS), privileged software requests 0.80 V at 2.2 GHz, and each value lies inside its own allowed range. What does the core do? Why is a trusted execution environment exposed to this, what did Intel ship after Plundervolt, and which defences still work against an attacker on the board?

> [!SOLUTION] Show solution
>
> 1. At 0.80 V the factor is 1.290. The critical path takes $400 \times 1.290 = 516$ ps, so every addition is correct only up to $1/(516\ \text{ps}) \approx 1.94$ GHz, and at 2.2 GHz some results are wrong. The control path takes 439 ps, which allows 2.28 GHz, so the core keeps running. The request lies in the band between faults and crash, which is where an attack works ([the safe region and the fault region](/undervolting-and-dvfs-fault-attacks#vf-plane)).
> 2. Power management belongs to the operating system, which a TEE distrusts, and the regulator feeds the whole core whatever mode it is in. Cores often share one voltage plane, so attacker code on one core lowers the supply while the victim computes on another ([why a TEE is exposed](/undervolting-and-dvfs-fault-attacks#tee-threat)).
> 3. Plundervolt (Murdock et al., IEEE S&P 2020) used an undocumented model-specific register that takes an 11-bit signed offset in units of 1/1024 V, about ±1 V, and faulted multiplications, AES-NI and RSA-CRT inside SGX. Intel's fix (CVE-2019-11157) disables the interface in firmware and makes its state part of SGX attestation, so a remote verifier can refuse platforms where it is enabled ([Plundervolt](/undervolting-and-dvfs-fault-attacks#plundervolt)).
> 4. Separate limits on voltage and frequency accept this request. A paired check that compares the frequency with what the voltage supports refuses it, but the safe boundary varies between chips, with temperature and with age. A timing sensor, a replica of the critical path made slightly slower, tracks both at once. Software checks inside the enclave also help: Minefield (Kogler, Gruss and Schwarz, USENIX Security 2022) places trap instructions that fault first, at an overhead of 148.4% on the protected enclave ([locking down DVFS](/undervolting-and-dvfs-fault-attacks#lockdown)).
> 5. VoltPillager (Chen et al., USENIX Security 2021) sent voltage commands on the unauthenticated bus between processor and regulator and worked on fully patched systems. Against that attacker the software lock does nothing, and only defences that watch the computation itself, sensors and checks, still apply.

### Question 21. What does one flipped bit do to a NAPOT entry? {#napot}

Machine-mode firmware sets `pmpcfg0` = 0x99 (locked, NAPOT, read-only) and `pmpaddr0` = 0x1041F, so that even machine-mode stores into the region trap. Which bytes does the entry protect? What does a fault that flips bit 0 of `pmpaddr0` do, what does a flip of bit 5 do, and what does a flip of bit 7 do? Does the lock bit protect the entry against such faults?

> [!SOLUTION] Show solution
>
> 1. A NAPOT value with $y$ trailing ones covers $2^{y+3}$ bytes. 0x1041F ends in five ones, so the region is $2^{5+3} = 256$ bytes. Clearing the ones gives the word address 0x10400, which is byte address 0x41000, so the entry covers 0x41000 to 0x410FF ([one flipped bit in a NAPOT entry](/faults-against-pmp-and-isolation#napot-flip)).
> 2. Bit 0 flipped gives 0x1041E, with no trailing ones: an 8-byte region at 0x41078, while the other 248 bytes match no entry. A machine-mode access that matches nothing succeeds, so they become writable.
> 3. Bit 5 is the zero that ends the size field. Flipping it gives 0x1043F, with six trailing ones: a 512-byte region from 0x41000, so the original 256 bytes stay protected and the 256 bytes above them become read-only for every mode, which may break whatever lives there.
> 4. Bit 7 flipped gives 0x1049F, whose size is unchanged, but the base word becomes 0x10480, byte 0x41200: the window has moved by $2^{7+2} = 512$ bytes and left the whole original region open (Figure 3).
> 5. The lock bit stops later software writes. It does nothing against a fault, which can corrupt the value as it is written or flip it afterwards, and a fault can clear L itself. Quénéhervé et al. (2026) report that multi-bit flips cleared L in 89% of such runs on CVA6 and 72% on Ibex, and that clearing bit 0 of the address made up over 69% of single-bit flips on CVA6 ([corrupting the written value](/faults-against-pmp-and-isolation#queneherve)).

![An address line from 0x41000 to 0x41400, on which the original locked region covers 0x41000 to 0x410FF; three rows below show the region after a flip: bit 0 leaves only 8 bytes at 0x41078, bit 5 doubles the region to 512 bytes from 0x41000, and bit 7 moves it to start at 0x41200](figures/napot-flip.svg)
*Figure 3. Where a locked NAPOT entry lands after one flipped bit of its address register. Hatched bytes of the original region are exposed to machine-mode stores.*

### Question 22. Skipped write or corrupted write, and how do you catch each? {#skip-vs-corrupt}

A real-time kernel switches the PMP from task A to task B in four instructions that all use register `a5`, which holds 0 before the switch: load a clear mask into `a5`, `csrc` it from `pmpcfg0`, load the new permission bits into `a5`, and `csrs` them into `pmpcfg0`. Which single instruction skips break isolation? Compare a skipped write with a corrupted write from the attacker's point of view, and say which of three defences catches which: reading the registers back and comparing them with a reference, a complemented shadow copy in hardware, and Nashimoto's jump-address masking.

> [!SOLUTION] Show solution
>
> 1. Skipping the `csrc`, or the load of its mask (which leaves `a5` at its earlier value, 0), leaves the bitwise OR of A's and B's bits, so A's rights survive into B. Skipping the second load leaves the clear mask in the register, so `csrs` sets every bit the clear mask covers, including L, X and W. Skipping `csrs` leaves B with no rights, and B faults on its first access, which fails safe. Three of the four single skips break isolation ([skipped writes and corrupted writes](/faults-against-pmp-and-isolation#skip-vs-corrupt)).
> 2. A skipped write is predictable: the register keeps its previous value, which in a task switch is the previous task's configuration, so the attacker knows in advance which rights it inherits. A corrupted write gives a distribution of values, and the attacker keeps the useful outcomes. Nashimoto, Suzuki, Ueno and Homma (TCHES 2022) read another application's memory on a RISC-V TEE by skipping one such write ([skipping the write on a real TEE](/faults-against-pmp-and-isolation#nashimoto)).
> 3. A read-back catches both, at the moment it runs. It misses a value flipped later, unless it is repeated before every switch into a protected domain, and it must run before L is set, because afterwards even machine mode cannot repair the entry. The comparison is itself a branch that needs software hardening.
> 4. A complemented shadow copy, written from the same data, catches any later flip of one copy. It misses a skipped write, where neither copy changes, and a value corrupted before it reaches the registers, which arrives as consistent wrong data ([defences](/faults-against-pmp-and-isolation#defences)).
> 5. Jump-address masking XORs each application's entry address with a hash of the PMP values it must run with, and unmasks it with a hash of the registers as they are. A skipped or corrupted write makes the jump land outside the application. Nashimoto et al. measured switches 1.8 and 2.2 times slower for their two TEE designs. Only a combination covers skipped writes, corrupted writes and later flips.

### Question 23. Where does boot code decide, and how many faults does it take? {#boot}

A boot ROM reads a fuse word that says whether secure boot is on, verifies the next stage's signature, and boots if the fuse says off or the verifier returned 0. List the places where a single fault can make it boot an unsigned image. A hardened version repeats the signature check three times, yet a published attack on a RISC-V microcontroller bypassed such repeated checks with one glitch. How, and what does hardened boot code do about it?

> [!SOLUTION] Show solution
>
> 1. Skipping the load of the fuse word leaves 0 in the register, which reads as "secure boot off". Skipping the load of the verifier's result leaves 0, which reads as "valid". Inverting either conditional branch falls into the boot code. Every decision that ends in a branch, or uses a value that a single fault can change, is a target: the fuse read, the header lengths, the hash comparison loop, the signature result, version checks and the jump address ([where boot code decides](/faults-against-secure-boot#decision-points)).
> 2. Repeating the check raises the faults the decision needs from one to three, because a skipped or inverted check is caught by the next one ([repeated checks](/faults-against-secure-boot#repeated-checks)).
> 3. The published case targeted data used before any check. Courk (2024) glitched the ESP32-C3 and ESP32-C6 boot ROMs while they copied the image header into a stack buffer. The copy length, loaded as the constant 8, sometimes became 0x208, so $\mathtt{0x208} - \mathtt{0x8} = \mathtt{0x200} = 512$ extra bytes of attacker-written flash overflowed the buffer and reached a return address ([one corrupted copy length](/faults-against-secure-boot#esp32-case)).
> 4. Hardened boot code removes the exploitable defaults: "valid" and "invalid" are words far apart in Hamming distance and 0 means neither. It writes the result twice in different encodings, treats disagreement between checks as an attack and counts alarms in non-volatile memory, lets only a taken branch reach the boot instruction, checks every length before a copy as often as the decision itself, keeps a flow counter, and inserts random delays. It reads results through `volatile` accesses or compiler barriers so the compiler cannot merge the checks, and the binary is inspected to confirm they survived ([hardened boot code](/faults-against-secure-boot#hardened-boot)).

### Question 24. Is three successes in a million attempts safe? {#multi-glitch}

Saß, Mitev and Sadeghi disabled TrustZone-M on microcontrollers whose security registers are duplicated, by injecting four voltage glitches in one boot. With their best parameters the whole attack succeeded in $3 \times 10^{-6}$ of attempts, and an automated setup made a million attempts in 36 hours. Attempts that disabled the first two protections but missed the duplicate register were detected by the hardware; they occurred in 0.0228 of attempts (2.28%). How often does the attack succeed in time, and how many detections occur per success? If the chip refused to boot for good at its 10th detection, what would the attacker's chance be? How do two random delays of 0 to 9 cycles change the odds, and how does the attacker find the timing of four glitches?

> [!SOLUTION] Show solution
>
> 1. A million attempts give $10^6 \times 3 \times 10^{-6} = 3$ successes in 36 hours, one every 12 hours ([multiple glitches](/faults-against-secure-boot#multi-glitch)).
> 2. Detected attempts occur at a rate of 0.0228, so there are $0.0228/(3 \times 10^{-6}) = 7{,}600$ detections per success. Detection without a lasting response only tells the attacker which glitches to adjust.
> 3. Ignoring attempts that do nothing, each event is a success with probability $q = 3 \times 10^{-6}/(3 \times 10^{-6} + 0.0228) \approx 1.3 \times 10^{-4}$. The attacker wins only if a success comes before the 10th detection:
>
>    $$
>    1 - (1 - q)^{10} \approx 0.0013,
>    $$
>
>    about one chip in 761.
> 4. A random delay of 0 to 9 cycles before each of two targets means a fixed schedule hits both only when both delays have their tuned values, probability $\frac{1}{10} \times \frac{1}{10} = \frac{1}{100}$, the factor the authors estimate. A fourth glitch that skips the delay instruction removes its randomness, so the delay code needs the same protection as the checks, and the random source must differ on every boot ([random delays](/faults-against-secure-boot#random-delays)). Ibex's [dummy instruction insertion](/mcu-timing-countermeasures#dummy-model) is a hardware way to move targets in time, with the same need for a fresh seed at every boot.
> 5. A joint search over 200 offsets per glitch needs $200^4 = 1.6 \times 10^9$ runs for four glitches. On a cooperative board that reports partial success, one sweep finds each target's offset, the offsets are made relative to the previous glitch and widened by $\pm 3$ cycles, and the combinations are tried together: $200 + 7^4 = 2{,}601$ runs ([finding the timing](/faults-against-secure-boot#parameter-search)).

<Quiz id="q6" />

## Evaluating fault resistance {#evaluation}

An evaluation decides whether a defence works against the faults it was built for. These questions cover the methods below silicon, how to read a campaign's counts, and how to compare two designs.

### Question 25. Simulation, emulation or formal analysis? {#ladder}

You must evaluate the fault resistance of a PMP unit before tape-out. Compare RTL fault simulation with saboteurs, FPGA emulation, formal fault analysis with a SAT solver, and a glitch campaign on a prototype: what does each give and what does each miss? For one PMP entry with 40 bits of state and an experiment of 4 clock edges, how many runs does an exhaustive single-flip campaign need, and how many state pairs does a double-flip analysis face with and without a shadow copy? Why does a rate from simulation not predict a rate on silicon?

> [!SOLUTION] Show solution
>
> 1. RTL simulation with saboteurs is cycle-exact, repeatable and shows every signal, but knows nothing below RTL: wire delays, placement, merged cells. Netlist simulation adds single-event upsets and transients at much lower speed. FPGA emulation runs the instrumented design at hardware speed; LiteInjector cut campaign time by a factor of 210 against an HDL simulator, but the emulated design is the original plus saboteurs. A glitch campaign gives real effects and no root cause ([the abstraction ladder](/fault-simulation-emulation-and-formal-analysis#ladder)).
> 2. Exhaustive single flips: $40 \times 4 = 160$ runs. A time-free analysis of the stored state faces $\binom{40}{2} = 780$ double flips and $\binom{40}{3} = 9880$ triples, and a shadow copy doubles the state to 80 bits, $\binom{80}{2} = 3160$ pairs ([one PMP entry, three methods](/fault-simulation-emulation-and-formal-analysis#three-methods)).
> 3. A time-free model is wrong where timing matters: a flip in a register before its configuration write is erased by the write, and a flip of the lock bit before the write locks the entry early and blocks the write.
> 4. A SAT solver treats the fault as a free input and returns either a counterexample or a proof for every fault in the stated set. The proof holds only for that set and property. SYNFI (Nasahl et al., TCHES 2022) proved a hardened state machine free of effective faults for any two of its modelled faults, none among 170,982 pairs, while three faults were effective in 0.02% of combinations ([formal fault analysis](/fault-simulation-emulation-and-formal-analysis#formal)).
> 5. A model's rate is conditional on the modelled fault having happened. On Ibex, 2,202 of 836,381 physical glitches, about 0.26%, corrupted a PMP register at all ([where the methods part from silicon](/fault-simulation-emulation-and-formal-analysis#limits)).

### Question 26. Census or sample, and which denominator? {#census}

A fault campaign on a 4-entry PMP unit in RTL flips each of its 152 state bits in each of 20 cycles, flips each of 8 internal decision signals in each of 13 access cycles, and applies stuck-at-0 and stuck-at-1 to all 160 sites. How many runs is that? The census finds 656 wrong allows among the 3040 state flips. Does this rate need a confidence interval? A published glitch campaign on CVA6 reports 4,267 runs that wrote into the protected region out of 1,970,001 glitches and 5,561 corrupted configurations. Can the rates be compared? A parity bit per register removes every wrong allow from state flips but none from decision-signal faults. Why?

> [!SOLUTION] Show solution
>
> 1. $152 \times 20 + 8 \times 13 + 160 \times 2 = 3040 + 104 + 320 = 3464$ runs ([the fault list](/lab-fault-campaign-on-the-pmp-checker#fault-list)).
> 2. The rate $656/3040 = 0.216$ is exact for this fault list and workload: every fault was run, so there is no sampling error. It holds only for the cycles and accesses chosen, because a fault shows its effect only on an access that probes it ([what the census found](/lab-fault-campaign-on-the-pmp-checker#exhaustive)).
> 3. The CVA6 rates are $4267/1970001 \approx 0.0022$ per glitch and $4267/5561 \approx 0.767$ per corrupted configuration. The census rate is per single-bit flip of a PMP state bit, a fault certain to happen once injected. Rates under different fault models and denominators cannot be compared as numbers; what carries over is the mechanism ([the lab next to a glitch campaign](/lab-fault-campaign-on-the-pmp-checker#published)).
> 4. Parity is computed over stored values. The decision signals are computed from those values afterwards, so a code on the registers never sees a fault in them. A countermeasure protects the signals it covers, which is why a campaign must sabotage logic as well as storage ([the parity extension](/lab-fault-campaign-on-the-pmp-checker#parity)).

### Question 27. Read a campaign result with an interval {#wilson}

A random sample of 300 injections into one design finds no wrong allow, and 300 injections into a second design find 3. Give the 95% Wald and Wilson intervals for both. What should a report state? A paper reports that an attack on the PMP registers succeeded in 3.30% of 100,000 runs without its countermeasure and in 0.00% with it. How should you read the second figure?

> [!SOLUTION] Show solution
>
> 1. The Wald interval $\hat p \pm z\sqrt{\hat p(1 - \hat p)/n}$ collapses for small counts. The Wilson interval keeps every $p$ for which the observed $\hat p$ lies within $z$ standard errors computed from $p$ itself ([the Wilson interval](/fault-campaign-statistics#wilson)):
>
>    $$
>    \frac{\hat p + \dfrac{z^2}{2n} \pm z\sqrt{\dfrac{\hat p(1 - \hat p)}{n} + \dfrac{z^2}{4n^2}}}{1 + \dfrac{z^2}{n}}.
>    $$
>
> 2. The program computes both intervals, and the sample sizes, tests and PARA numbers of Questions 18 and 28:
>
>    ```python id="stats-prog"
>    # Interval, sample-size and test arithmetic for the campaign questions. No randomness.
>    from math import ceil, log, sqrt
>    Z = 1.959964                          # the 97.5% point of the standard normal
>
>    def wilson(x, n, z=Z):
>        c, h = x / n + z * z / (2 * n), z * sqrt(x / n * (1 - x / n) / n + z * z / (4 * n * n))
>        return (c - h) / (1 + z * z / n), (c + h) / (1 + z * z / n)
>
>    def wald(x, n, z=Z):
>        h = z * sqrt(x / n * (1 - x / n) / n)
>        return x / n - h, x / n + h
>
>    for x in (0, 3):
>        print(f"{x}/300: Wald [{wald(x, 300)[0]:.5f}, {wald(x, 300)[1]:.5f}],"
>              f" Wilson [{wilson(x, 300)[0]:.5f}, {wilson(x, 300)[1]:.5f}]")
>    print(f"margin 0.015, p unknown: n = {ceil(Z * Z * 0.25 / 0.015 ** 2)}")
>    A = 0.015 ** 2 * (5000 - 1) / (Z * Z * 0.25)
>    print(f"Leveugle, N = 5000: A = {A:.4f}, n = {ceil(5000 / (1 + A))}")
>    print(f"zero events, bound 0.001 at 95%: n = {ceil(log(0.05) / log(1 - 0.001))}")
>    p1, p2, pool = 30 / 500, 18 / 500, 48 / 1000
>    print(f"unpaired 30/500 vs 18/500: z = {(p1 - p2) / sqrt(pool * (1 - pool) * 2 / 500):.2f}")
>    print(f"paired b = 12, c = 0: z = {12 / sqrt(12):.2f}, exact p = {2 * 0.5 ** 12:.6f}")
>    Y, q = 365 * 24 * 3600 / 0.064, (1 - 0.002 / 2) ** 20000
>    print(f"PARA p = 0.002, N = 20000: q = {q:.3e}, failures per year = {Y * q:.2f}")
>    print(f"p for 1e-15 per year: {2 * (1 - (1e-15 / Y) ** (1 / 20000)):.5f}")
>    ```
>
>    ```text id="stats-out" output-of="stats_q"
>    0/300: Wald [0.00000, 0.00000], Wilson [0.00000, 0.01264]
>    3/300: Wald [-0.00126, 0.02126], Wilson [0.00341, 0.02898]
>    margin 0.015, p unknown: n = 4269
>    Leveugle, N = 5000: A = 1.1712, n = 2303
>    zero events, bound 0.001 at 95%: n = 2995
>    unpaired 30/500 vs 18/500: z = 1.78
>    paired b = 12, c = 0: z = 3.46, exact p = 0.000488
>    PARA p = 0.002, N = 20000: q = 2.041e-09, failures per year = 1.01
>    p for 1e-15 per year: 0.00545
>    ```
>
> 3. For zero events the Wald interval claims the rate is exactly 0, a certainty 300 trials cannot give. Wilson's upper limit simplifies to $z^2/(n + z^2) = 3.8415/303.8415 = 0.01264$: no wrong allow in 300 injections is consistent with a true rate of up to about 1.3% (Figure 4).
> 4. For 3 events Wald's lower limit is negative, a rate no design can have, while Wilson gives 0.00341 to 0.02898 ([where the Wald interval fails](/fault-campaign-statistics#wald)).
> 5. A report states the fault model, the fault space, how faults were selected and with which seed, $n$, the count in every outcome class and the interval method. The 0.00% of 100,000 runs, if the count was zero, has a Wilson upper limit of $3.8415/(100\,000 + 3.8415) \approx 0.0038\%$: a strong result for random faults of that model, and a weaker statement than "never". A printed 0.00% also allows up to 4 events in 100,000, so the count belongs in the report.

![Two horizontal interval bars on a rate axis from 0 to 3%. For 0 of 300, Wald is a single point at 0 and Wilson runs from 0 to 1.264%. For 3 of 300, Wald runs from below zero to 2.126% and Wilson from 0.341% to 2.898%.](figures/wilson-wald.svg)
*Figure 4. Wald and Wilson 95% intervals for 0 and 3 wrong allows in 300 injections. The Wald interval collapses at zero and leaves the possible range at three.*

### Question 28. How many injections, and is the new design better? {#sample-size}

You want a design's wrong-allow rate to within ±1.5 percentage points at 95% confidence and know nothing about it in advance. How many random injections do you need from an effectively unlimited fault space, and how many from a space of 5000 faults? How many injections with zero wrong allows would bound the rate below 0.1%? Then two designs are compared. Separate samples of 500 injections give 30 and 18 wrong allows. When the same 500 faults are injected into both designs, 18 are wrong allows in both, 12 only in the first design, and none only in the second. Is the second design better?

> [!SOLUTION] Show solution
>
> 1. With the worst case $p = 0.5$, the margin formula gives $n = z^2 p(1-p)/\delta^2 = 1.96^2 \times 0.25/0.015^2$, which rounds up to 4269 ([how many injections](/fault-campaign-statistics#sample-size)).
> 2. Drawing distinct faults from a finite space adds the finite-population factor. Leveugle, Calvez, Maistri and Vanhauwaert (DATE 2009) gave
>
>    $$
>    \begin{aligned}
>    A &= \frac{e^2 (N-1)}{t^2 p(1-p)} = 1.1712,\\
>    n &= \frac{N}{1 + A} = \frac{5000}{2.1712} \approx 2303,
>    \end{aligned}
>    $$
>
>    which is 46% of the space, so a census at 5000 runs costs about twice as much and gives the exact answer.
> 3. If the true rate were $p_0 = 0.001$, zero events in $n$ runs would happen with probability $(1 - p_0)^n$. Making that at most 5% needs $n \ge \ln 0.05/\ln(1 - p_0)$, which rounds up to 2995, about $3/p_0$.
> 4. Treated as independent samples, the pooled test gives $z = 1.78$, below 1.96, so it cannot tell the designs apart ([comparing two designs](/fault-campaign-statistics#compare)).
> 5. Paired, only the discordant faults carry information: $b = 12$ and $c = 0$. McNemar's test gives $z = (b - c)/\sqrt{b + c} = 3.46$, and the exact version, all 12 discordant faults going the same way, has probability $2 \times 0.5^{12} \approx 0.000488$. Pairing removes the variation between faults.
> 6. A fair comparison reports every outcome class for both designs. A countermeasure can lower wrong allows by turning harmless faults into alarms that reset the device, and the hardened design has extra flip-flops that are fault sites too.

<Quiz id="q7" />

## Hardware and software countermeasures {#countermeasures}

The last group asks what each countermeasure detects, what it misses and what it costs. Interviewers like answers that name the fault a defence was never built for.

### Question 29. DMR, TMR and lockstep: what does each catch? {#lockstep}

Three copies of a register hold the byte 0x2A, and a majority voter combines them bit by bit. What does the voter output if one copy is wrong, and what if two copies have the same bit 6 flipped? A dual-core lockstep processor compares two cores every cycle. Why does Ibex delay the shadow core by a cycle, what does lockstep cost, and what can it not detect?

> [!SOLUTION] Show solution
>
> 1. For one bit the voter computes $(a \wedge b) \vee (b \wedge c) \vee (a \wedge c)$. One wrong copy is outvoted, so triple modular redundancy (TMR) corrects it, while dual modular redundancy (DMR), two copies and a comparator, can only detect the disagreement ([spatial redundancy](/fault-countermeasures-in-hardware#spatial)).
> 2. With bit 6 flipped in two copies, those copies hold $\mathtt{0x2A} \oplus \mathtt{0x40} = \mathtt{0x6A}$, the voter elects 0x6A, and nothing signals a problem. Against an attacker who can produce two identical faults, majority correction turns a detected disagreement into an accepted wrong value, so secure designs treat disagreement as an alarm.
> 3. A voltage dip or a wide EM pulse can hit both cores in the same cycle. With no offset both execute the same instruction there and compute the same wrong result, a common-mode fault that the comparator cannot see. With an offset the glitch lands on different instructions in the two cores (Figure 5). Ibex's `LockstepOffset` parameter is 1 cycle by default.
> 4. Tedeschi et al. (IEEE Access 2026) measured on Ibex 129% more area for dual-core lockstep and 220% for triple-core lockstep, against 86% more area and 1.9 times the run time for their Temporal Lockstep, which runs every instruction twice on one pipeline ([temporal redundancy](/fault-countermeasures-in-hardware#temporal)).
> 5. Lockstep misses a fault in the comparator, which must be hardened logic, and a fault that stops both cores, because two silent cores agree. Ibex therefore watches its gated clock with an independent copy of the enable signal. Lockstep also detects coarsely: it flags every fault that reaches an output, harmful or not.

![Two panels compare lockstep without and with an offset. Without an offset, the main and shadow cores both execute instruction C when a glitch strikes, so both compute the same wrong result and the comparator agrees. With a one-cycle offset, the glitch hits instruction C in the main core and instruction B in the shadow core, and the comparator flags the mismatch.](figures/lockstep-offset.svg)
*Figure 5. A die-wide glitch against dual-core lockstep. Without an offset both cores fail the same way; a one-cycle offset makes the same glitch hit different instructions.*

### Question 30. Parity, SECDED or a complemented shadow copy? {#codes}

A core has 20 PMP registers of 32 bits each, and you may add redundancy to them only. Compare the storage cost of one parity bit per register, a detect-only SECDED code with 7 check bits per register, and a complemented shadow copy. Which faults does each miss? Why is a correcting SECDED decoder dangerous against an attacker? Finally, light sensors that see a laser spot within $R = 10$ µm sit on a square grid of pitch 40 µm: what fraction of spot positions do they see?

> [!SOLUTION] Show solution
>
> 1. The configuration is $20 \times 32 = 640$ bits. Parity adds 20 bits (3.1%), SECDED $20 \times 7 = 140$ bits (21.9%), and a shadow copy another 640 bits (100%) plus a comparator ([information redundancy](/fault-countermeasures-in-hardware#information)).
> 2. Parity has minimum distance 2. It catches every odd number of flips and no even number, and a register cleared to zero passes, because zero has even parity.
> 3. Ibex's SECDED code has distance 4 and, used only to detect, catches every change of up to three bits. For larger changes 1 in 128 possible differences escapes, among them the inversion of all 32 data bits with the check bits unchanged. Ibex raises an alert and never corrects.
> 4. A complemented shadow copy catches any fault that pushes both copies toward the same value, such as clearing both. It misses the same bit flipped in both copies: of the $\binom{64}{2} = 2016$ double flips of the two copies, those 32 pairs, 1.59%, escape ([shadow registers](/fault-countermeasures-in-hardware#shadow)).
> 5. A correcting decoder repairs the bit that a nonzero syndrome names. Three flips often produce the syndrome of a single flip, so the decoder flips a fourth bit and returns a wrong value with no alarm, the same effect as the (72,64) code in [Question 19](#rh-defences). Correction suits rare random upsets and hides deliberate faults.
> 6. None of the three catches a skipped write, which leaves a valid old value with valid check bits, or a wrong value computed upstream, which is encoded correctly. Those need a read-back or a stored snapshot.
> 7. Each sensor covers a circle of area $\pi R^2$ in a cell of area $s^2$, so for $s \ge 2R$ the fraction seen is ([where to put light sensors](/fault-countermeasures-in-hardware#light-sensors))
>
>    $$
>    f = \frac{\pi R^2}{s^2} = \frac{\pi \times 10^2}{40^2} \approx 19.6\%.
>    $$
>
>    Full coverage needs $s \le R\sqrt 2 = 14.1$ µm, about 5000 sensors per square millimetre. Sensors protect the place and the medium they were designed for, which is why secure chips combine them with redundancy.

### Question 31. Hardened booleans and duplicated instructions {#hardened}

OpenTitan's hardened booleans encode true as 0x739 and false as 0x1d4 in hexadecimal. Why these values? How many ways are there to flip 8 bits of a 32-bit word, and how many of them turn false into true? A smart card decrements a PIN try counter with `lw a3`, `addi a3, a3, -1` and `sw a3`. Why can the three instructions not simply be duplicated, how are they rewritten so that each can be duplicated, and which faults still defeat the result?

> [!SOLUTION] Show solution
>
> 1. $\mathtt{0x739} \oplus \mathtt{0x1d4} = \mathtt{0x6ed}$, which has 8 ones, so the two values are at Hamming distance 8. They fit in 11 bits, so one `li` loads either, and they are not complements of each other. Code accepts only these two values and treats anything else, including 0 and all ones, as an attack ([hardened booleans](/fault-countermeasures-in-software#hardened-booleans)).
> 2. There are $\binom{32}{8} = 10\,518\,300$ ways to flip 8 bits of a 32-bit word, and exactly 1 turns false into true: the one that flips the 8 differing positions. A change of fewer than 8 bits always gives an invalid value that an exact test catches.
> 3. The comparison that reads a hardened value is still a branch, so OpenTitan emits a test and its inverse around a trapping `unimp`: skipping one branch runs into the trap.
> 4. Duplicating `addi a3, a3, -1` as it stands decrements twice, so the counter falls by 2 even without a fault. Moro et al. (Journal of Cryptographic Engineering 2014) duplicate only idempotent instructions, whose destination differs from all their sources. The rewrite is `lw a3`, `lw a3`, `addi t0, a3, -1`, `addi t0, a3, -1`, `sw t0`, `sw t0`, and any single skip is masked ([duplicating instructions](/fault-countermeasures-in-software#duplication)).
> 5. Two skips that remove both copies of one instruction defeat it. Of the $\binom{6}{2} = 15$ pairs of skipped steps, the pair that removes both stores leaves the counter unchanged, an attack, and the pairs that remove both loads or both `addi` store a wrong value. Rivière et al. (HOST 2015) produced exactly this kind of fault with an EM pulse that replayed four instructions and skipped the next four, in up to 96% of tuned attempts.
> 6. Moro et al. measured 113.7% more cycles and 202% more code on an AES, and an optimising compiler deletes duplicates it can prove redundant, so duplication is applied in assembly, after optimisation or behind a compiler barrier.

### Question 32. Step counters and infective computation {#counters-infection}

A function of 4 statements is protected with a step counter that starts at 10: before each statement the code checks the counter's expected value and increments it, and the caller checks the final value. What value does the caller expect, which jumps escape the counter, and what does the scheme cost? A cipher's last round is protected by computing it twice; when the results differ, one variant releases the faulty value XORed with a public function of the difference, and another releases a fresh random value. Which variant stops differential fault analysis, and why?

> [!SOLUTION] Show solution
>
> 1. Numbering statements from 1, the check before statement $s$ expects $c_0 + s - 1$, and after all 4 statements the caller expects $c_0 + N = 10 + 4 = 14$ ([step counters](/fault-countermeasures-in-software#flow-counters)).
> 2. A jump that skips or repeats two or more statements, or skips a statement together with its check, lands on a check that sees the wrong value and stops the program. A jump over exactly one statement onto the check that follows it escapes, because nothing incremented the counter in between. Lalande, Heydemann and Berthomé (ESORICS 2014) proved this guarantee with a model checker; duplication covers the one-statement case.
> 3. On a Cortex-M3 they measured execution time up by 109% to 400.5%. OpenTitan's counters start at different 11-bit values and grow by 0x5a per step, so a flipped bit or a stale count from another function does not look valid.
> 4. A fixed infection scrambles the output deterministically. The attacker scrambles each key guess's prediction the same way and filters as before, so it stops nothing. A random infection makes the released value uniform whatever the key, so every test rejects the right guess as often as any other ([infective computation](/fault-countermeasures-in-software#infection)).
> 5. Infection removes the comparison branch that a second fault could skip, but every byte, every round and the round counter must be covered: published infective AES schemes fell to faults in the parts they did not cover.

<Quiz id="q8" />

## A whiteboard question {#whiteboard}

A design question closes most interviews. It has no single right answer: the interviewer wants a plan with numbers, stated assumptions and an evaluation.

### Question 33. Harden the secure-boot check of a microcontroller {#design}

You design the boot ROM and the protection hardware of a RISC-V microcontroller that verifies a signed firmware image and then locks a PMP region around its keys. The attacker owns boards, can glitch the clock and the supply with a multi-glitch platform, and has an EM probe, but no laser. Propose the hardware and software countermeasures, estimate with the numbers of this part how much each buys, and say how you would evaluate the result.

> [!SOLUTION] Show solution
>
> 1. **Threat model.** Clock and voltage glitches and EM pulses give skips, inverted branches and corrupted register values. The boot path runs identically after every reset and the attacker can retry indefinitely, so the design must assume multiple faults per boot ([Question 24](#multi-glitch)) and bound the number of attempts.
> 2. **Decision.** Hardened booleans such as 0x739 and 0x1d4, at distance 8, with 0 and all ones invalid; the verifier writes its result twice in different encodings; three checks read different copies with different instructions; disagreement raises an alarm; only a taken branch reaches the boot instruction ([Question 23](#boot), [Question 31](#hardened)).
> 3. **Data before the decision.** Every header length is checked against its buffer before any copy, as often as the decision itself, because the ESP32 case went around repeated checks through a copy length. A step counter, checked with the hardened compare, catches jumps over a check.
> 4. **Timing.** Two random delays of 0 to 9 cycles from a fresh hardware random source cut a fixed glitch schedule's success by a factor of 100 for about 9 extra cycles on average. Protect the delay instructions too, since a skipped delay removes its randomness.
> 5. **Response.** Count alarms in one-time-programmable memory and stop booting for good at the 10th. With the published multi-glitch rates this leaves about 0.0013 chance of success per chip, against one success every 12 hours without the counter.
> 6. **Hardware.** A glitch detector on the clock, a continuous voltage monitor rather than a sampling one, and a timing sensor that tracks the critical path; a complemented shadow copy of the PMP registers; read-back of the PMP configuration against a reference before L is set; an alert handler that escalates to wiping keys.
> 7. **Cost.** Software hardening costs code and cycles in a boot path that runs once per reset, which is cheap. The shadow PMP doubles 640 bits of configuration if all 20 registers are covered. Sensors cost little area and no time.
> 8. **Evaluation.** Exhaustive instruction-level fault simulation of the binary that ships, for single faults and every pair, reporting the smallest number of faults that bypasses each decision and each pre-check value; RTL saboteur campaigns on the PMP unit with its shadow copy, logic as well as storage; and physical glitch and EM campaigns over offset, width and depth. Zero bypasses in 3000 random physical attempts bound the rate below $3.8415/3003.8415 \approx 0.13\%$ at 95% for that fault model, and an aimed attacker is assessed separately by a census of the sensitive window.
> 9. **Where it breaks.** Faults that change several instructions at once, a laser that hits both shadow copies, and faults in the comparator or alert logic. The evaluation must say how many faults per boot it assumed.

## Physical attacks on memory {#next}

Every fault in this part disturbed the computation. The next part turns to the memory outside the chip: an attacker who can freeze DRAM, probe the bus or insert an interposer reads and rewrites data without causing any fault at all. It begins with [physical attacks on memory](/physical-attacks-on-memory), where Rowhammer's lesson from [Question 17](#pte-flip) returns: integrity checks catch changed data, and only encryption hides it.
