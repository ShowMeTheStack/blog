---
title: "Fault Countermeasures in Hardware: Lockstep, Temporal Redundancy, Parity/ECC and Sensors"
slug: "fault-countermeasures-in-hardware"
date: "2026-12-24"
updated: "2026-12-24"
description: "Hardware notices a fault by computing twice in space or in time, by storing check bits next to the data, or by sensing the conditions an injection needs. This chapter works through lockstep, temporal lockstep and instruction replay, parity, SECDED and shadow registers, and glitch and light sensors, with what each one misses and what it costs."
tags: [hardware-security, fault-injection, countermeasures, lockstep, redundancy, ecc, sensors, ibex]
series: "hardware-security"
series_order: 135
teaches: [hws-spatial-redundancy-lockstep, hws-temporal-redundancy, hws-information-redundancy, hws-glitch-and-light-sensors]
mentions: [error-detection-ecc, hws-alert-handler-and-escalation]
prerequisites: [lab-fault-campaign-on-the-pmp-checker]
merged_from: []
---

The chapters before this one broke things: a shortened clock cycle or a supply dip made a register latch a wrong value, a laser spot flipped a stored bit, and a campaign on a PMP unit counted how often one flip turned a denied access into an allowed one. This chapter takes the designer's side and asks what a chip can do in hardware so that such a fault is noticed before it does harm.

Every hardware countermeasure rests on one of two ideas. Redundancy computes the same thing twice and compares, with a second copy of the logic or with the same logic a moment later, or stores a few extra bits that make most corruptions of the data visible. Sensing watches the supply, the clock, the light and the temperature for the abnormal conditions an injection needs. The chapter runs a small model of each family and ends with what each one misses and what it costs.

**Prerequisites:** the [fault campaign on the PMP unit](/lab-fault-campaign-on-the-pmp-checker#classify), which classifies outcomes as masked, wrong deny and wrong allow, and the [fault models](/fault-models#parameters) that describe a fault by location, timing, multiplicity and effect.

## Detect, correct or prevent {#policies}

A countermeasure can act at three points. **Prevention** makes the fault harder to inject: a metal shield over the die, a regulator that smooths the supply, random dummy cycles that move the target instruction in time. **Detection** notices that something went wrong and raises an alarm. **Correction** repairs the effect and carries on. Detection and correction both need redundancy, a second source of truth to compare against, and it comes in three forms. **Spatial redundancy** copies the hardware. **Temporal redundancy** repeats the work on the same hardware later. **Information redundancy** adds check bits to data. Sensors form a fourth family that detects the injection itself rather than its effect.

A detection is worth only as much as the reaction wired to it. In a secure chip the alarm goes to an alert handler that counts alerts, raises an interrupt and, if the alerts continue or software does not respond, escalates to wiping keys and resetting the chip, as [the OpenTitan case study](/case-study-opentitan#alert-handler) describes. Every mechanism below ends in an error signal of this kind.

Faults corrupt either the **data flow**, the values the datapath produces and consumes, or the **control flow**, the order in which instructions run. This chapter mostly protects data and state; control flow has its own defences in [hardware CFI monitors](/hardware-cfi-monitors) and the [software countermeasures](/fault-countermeasures-in-software#flow-counters) of the next chapter.

## Spatial redundancy: DMR, TMR and lockstep {#spatial}

The most direct check is to build the circuit twice. **Dual modular redundancy** (DMR) feeds two copies the same inputs and compares their outputs; a mismatch says one copy is wrong but not which. **Triple modular redundancy** (TMR) uses three copies and a **majority voter** that outputs, for each bit, the value at least two copies agree on, so it corrects one faulty copy and keeps running.

For one bit the voter is $(a \wedge b) \vee (b \wedge c) \vee (a \wedge c)$. Applied bit by bit to a word, it can survive two wrong copies as long as they are wrong in different bits. The program votes on three copies of the byte 0x2A; its second half models a small core twice, as a lockstep pair would.

```python title="voter.py"
"""Bitwise majority voting (TMR) and lockstep with and without an offset, on a toy core."""


def vote(a, b, c):
    return (a & b) | (b & c) | (a & c)        # each output bit is the majority of three


good = 0x2A
print(f"one copy wrong:         {vote(good, good, good ^ 0x40):#04x}")
print(f"two copies, other bits: {vote(good ^ 0x40, good ^ 0x01, good):#04x}")
print(f"two copies, same bit:   {vote(good ^ 0x40, good ^ 0x40, good):#04x}")


def run(n, glitch, offset):
    """Instruction i runs in cycle i + offset; a glitch flips bit 6 of that cycle's result."""
    acc, out = 1, []
    for i in range(n):
        acc = (acc * 5 + i) & 0xFF
        if i + offset == glitch:
            acc ^= 0x40
        out.append(acc)
    return out


N = 16
clean = run(N, None, 0)
for d in (0, 1, 2):                           # the shadow core runs d cycles behind
    caught = wrong = 0
    for g in range(N):                        # one glitch per run, hitting both cores in cycle g
        main, shadow = run(N, g, 0), run(N, g, d)
        caught += main != shadow              # the comparator sees every output
        wrong += main[-1] != clean[-1]
    print(f"offset {d}: {caught} of {N} glitches detected, {wrong} wrong results")
```

```text output-of="voter"
one copy wrong:         0x2a
two copies, other bits: 0x2a
two copies, same bit:   0x6a
offset 0: 0 of 16 glitches detected, 16 wrong results
offset 1: 16 of 16 glitches detected, 16 wrong results
offset 2: 16 of 16 glitches detected, 16 wrong results
```

The first two votes give the correct 0x2A; in the third, two copies have bit 6 flipped, the voter elects 0x6A, and nothing signals a problem.

**Lockstep** applies DMR or TMR to a whole processor core: two cores (dual-core lockstep, DCLS) or three (triple-core lockstep, TCLS) run the same program, and their outputs are compared every cycle. Ibex, the open RISC-V core from lowRISC, has a DCLS option. Its second copy, the **shadow core**, receives a delayed version of every input, and each of its outputs is compared with a delayed version of the main core's output. Any mismatch raises the core's internal major alert.

![Block diagram of dual-core lockstep. The inputs go straight into the main core and, through a delay of d cycles, into the shadow core. The main core's outputs go to the bus and, through a second delay of d cycles, into a comparator; the shadow core's outputs go only to the comparator. A mismatch raises the major alert. A note says that the register file and cache RAMs use check bits instead of a copy.](figures/lockstep.svg)

*Figure 1. Dual-core lockstep with an offset of d cycles, as in Ibex. Only the main core drives the bus.*

The second half of the program shows why the delay is there. A voltage dip or a wide electromagnetic pulse disturbs the whole die, so it can hit both cores in the same cycle. A fault that hits every copy in the same way is a **common-mode fault**. With no offset both cores execute the same instruction in that cycle and compute the same wrong result: 0 of 16 glitches were detected, and all 16 runs ended wrong. With an offset of one or two cycles the glitch lands on different instructions in the two cores, and every glitch was caught. The count of wrong results stays at 16 because lockstep only detects: the main core's result is still wrong, but the comparator raises the alert every time, so the chip can stop before using it. Tedeschi and co-authors note that several commercial processors use this **temporal diversity** in their DCLS cores. In the Ibex RTL the parameter `LockstepOffset` sets the delay, 1 cycle by default.

Lockstep has its own blind spots. The comparator is a single point of failure, so it must be built from hardened logic. A fault that stops both cores goes unseen, because two silent cores agree. Ibex documents this case: both cores and the comparator run on the gated core clock, so a fault in the clock-gating cell would stop all three. Ibex therefore recomputes the clock enable from an independent copy of the busy signal and watches the gated clock with a toggle flip-flop sampled in the ungated domain, raising a major alert if an enabled clock did not toggle.

The cost is area. On the same Ibex core, Tedeschi and co-authors measured DCLS at 129% more area and TCLS at 220% more, and Nasahl and Mangard note that OpenTitan's lockstep option more than doubles the CPU's area. Ibex saves some of it by not duplicating the register file and instruction-cache memories, which are protected by check bits instead. Lockstep also detects coarsely: it flags every fault that reaches an output, harmful or not. In the same study, DCLS flagged about 25% of injected faults, while only 7-8% changed the program's result on the unprotected core.

<Quiz id="q1" />

<Quiz id="q2" />

## Temporal redundancy: the same hardware twice {#temporal}

Temporal redundancy runs an operation, runs it again on the same hardware, and compares, trading time for area. A short transient usually hits only one of the two runs. Two limits are built in. A permanent fault such as a stuck-at bit gives the same wrong answer both times. And an attacker who holds a fault condition for the whole duration, such as a supply lowered for many cycles, makes the same slow path fail in both runs, because both use the same logic on the same operands.

### Temporal Lockstep on Ibex {#temporal-lockstep}

In 2026, Tedeschi, Nadalini, Tortorella, Grillotti, de Ambroggi, Guidetti, Benini and Rossi described **Temporal Lockstep** (TL) in IEEE Access, with a silicon prototype. Their threat is radiation: a **single event transient** (SET), a short pulse in combinational logic that a flip-flop may capture, and a **single event upset** (SEU), a flipped storage bit. The target is a small automotive controller where two or three full cores cost too much area.

The base is Ibex in its two-stage form, a fetch stage (IF) and a combined decode and execute stage (ID/EX). The prefetch buffer hands each instruction to ID/EX twice in a row. The first copy, labelled **Non-Commit**, executes, but its results go only into small comparison buffers for the register file, the CSRs, the branch target and the load-store unit; a Non-Commit store never reaches memory. The second copy, labelled **Commit**, executes again from the same state and its results are compared with the stored ones. Only if every comparison agrees does the instruction write a register, a CSR or memory.

The labels are protected too: Commit is the 4-bit value 0x5 (0101) and Non-Commit is 0xA (1010), which differ in all four bits, so a single flip produces an invalid label and triggers recovery. OpenTitan's [multi-bit booleans](/case-study-opentitan#countermeasure-names) use the same idea. Logic that makes the two runs happen cannot be protected by running twice: the controllers, the program counters and the prefetcher's request logic. TL triplicates these, and also the register file and CSRs, choosing TMR over an error-correcting code because Ibex's flat pipeline has no room for decoding logic on its critical path.

![Timeline of Temporal Lockstep over eight cycles. The ID/EX row holds instruction 1 Non-Commit in cycle 1, instruction 1 Commit in cycle 2, instruction 2 Non-Commit in cycle 3 and instruction 2 Commit in cycle 4. A fault mark over cycle 3 corrupts instruction 2 Non-Commit. The check row reads save, ok, save, bad. Cycles 5 and 6 are a flush and a refetch, and instruction 2 runs again in cycles 7 and 8, where the check reads ok.](figures/temporal-lockstep.svg)

*Figure 2. Temporal Lockstep: every instruction runs twice in ID/EX, and state changes only when the Commit run matches the Non-Commit run.*

On a mismatch the pipeline is flushed and fetching restarts from a recovery PC. If the faulty instruction has $N_{ID/EX}$ cycles left in ID/EX, recovery takes $N_{ID/EX} + 2$ cycles, the two being the flush and the restart of fetching. For a single-cycle instruction, $N_{ID/EX} = 1$ and the worst case is 3 cycles; a division, the longest instruction at 37 cycles, bounds how long detection can take.

The prototype was built in TSMC 65 nm CMOS, where the protected core occupies 0.095 mm². Against plain Ibex at a 250 MHz target, TL costs 86% more area, against 129% for DCLS and 220% for TCLS. Its maximum frequency falls to 0.90 times the baseline (0.96 and 0.95 for DCLS and TCLS), because voters and comparators sit on the critical path. A CoreMark iteration takes 1.9 times as long, a little under double because Non-Commit memory operations do not wait for memory, and energy per iteration is 2.53 times the baseline. Controllers of this class run at 48-64 MHz, so the authors argue that doubling the clock to about 100 MHz absorbs the extra cycles.

Coverage came from fault injection into the synthesised netlist, with SETs as single-cycle pulses on random nets and SEUs as flipped storage bits. With 1.5 million sampled faults and the worst case $p = 0.5$, the margin at 99% confidence is

$$
\begin{aligned}
e &= z_{0.995}\sqrt{\frac{p(1-p)}{n}} \\
  &= 2.576 \times \sqrt{\frac{0.5 \times 0.5}{1.5 \times 10^{6}}} = 0.105\%,
\end{aligned}
$$

the $\pm 0.105\%$ the paper reports (see [sample sizes](/fault-campaign-statistics#sample-size)). TL detected and corrected 9.4% of faults in a control workload and 6.6% in a matrix multiplication, close to the 7.46% and 6.92% that changed the result on the unprotected core, so it recovers far less often than DCLS needlessly would. About 0.5% of faults hung the core and 0.04% to 0.09% gave an undetected wrong result, all from faults inside the TMR voters. The authors report 99.4% fault coverage and a 92% average reduction in faulty outcomes. These are random radiation faults, one per run: no attacker is modelled, and a sustained glitch spanning both runs of an instruction is outside the model.

### Replay with a vote, and when correction hurts {#replay}

A 2026 doctoral thesis by Quénéhervé builds temporal redundancy into CVA6, a larger 64-bit RISC-V core, and tests it against an attacker. Eligible instructions are captured at the input of the decode stage and executed several times, a voter elects the majority result, and **write-path checks** verify that the voted value reached the register file. One policy triplicates every instruction; the other replays a random number of times between 3 and 8. On an FPGA the core grew by 13.7% in lookup tables and 6.2% in flip-flops, its maximum frequency fell by about 24%, and triplication made execution 2 to 2.5 times slower.

Under clock glitching aimed at the code that configures the PMP, the mechanism exposed 55.8% of the PMP corruptions with triplication and 32.8% with random replays, mostly through the write-path checks. The voter, however, worked against security. Among the runs in which it saw the replays disagree, it elected a wrong majority in 327 of 4542 (7.2%) with triplication and 1092 of 7813 (14.0%) with random replays, each time validating a corrupted value. The attack success rate was 0.27% and 0.24%, against 0.19% for the unprotected core. A fault injected before the capture point was copied into every replay, so the protection window runs only from capture to the vote.

This is the third line of the voter program at the scale of a core. Against an attacker who can produce two identical faults, majority correction turns a detected disagreement into an accepted wrong value, so a secure design treats disagreement as an alarm.

<Quiz id="q3" />

## Information redundancy: parity and codes {#information}

Information redundancy stores a few **check bits** beside each word, computed from the data, and recomputes them on every read. A **parity bit** makes the number of ones even, so any odd number of flips is seen and any even number is not.

The strength of a code is its **minimum distance** $D$, the fewest flips that turn one valid code word into another. A code of distance $D$ detects every pattern of up to $D - 1$ flips and can correct up to $\lfloor (D-1)/2 \rfloor$. Parity has $D = 2$. A **SECDED** code (single error correction, double error detection) has $D = 4$: it corrects one flip and detects two, or, used only to detect, catches every pattern of up to three. [The Hamming-code section](/disk-management-swap-space-and-raid#ecc) builds such a code bit by bit; here is the one Ibex uses.

With its security option set, Ibex stores the register-file data in one memory and 7 check bits per register in a second memory driven by the shadow core, computed by this encoder:

```verilog id="ibex-secded-enc"
  always_comb begin : p_encode
    data_o[31:0] = data_i;
    data_o[32] = (^(data_i & 32'h2606BD25));
    data_o[33] = (^(data_i & 32'hDEBA8050)) ^ 1'b1;
    data_o[34] = (^(data_i & 32'h413D89AA));
    data_o[35] = (^(data_i & 32'h31234ED1)) ^ 1'b1;
    data_o[36] = (^(data_i & 32'hC2C1323B));
    data_o[37] = (^(data_i & 32'h2DCC624C)) ^ 1'b1;
    data_o[38] = (^(data_i & 32'h98505586));
  end
```

Full module: [`prim_secded_inv_39_32_enc`](https://github.com/lowRISC/ibex/blob/85b41d552f14f17c3ef7e45d49f92fa216289785/vendor/lowrisc_ip/ip/prim/rtl/prim_secded_inv_39_32_enc.sv#L12-L21) in Ibex's vendored primitives.

Each check bit is the parity of the data bits one mask selects. Every data bit appears in exactly three masks and no two data bits in the same three, the column rule of a Hsiao code, which gives distance 4. On every read the decoder recomputes the check bits from the stored data and XORs them with the stored check bits; the result is the **syndrome**. A clean word gives 0, a single flipped check bit gives a single 1 in that bit's place, and a single flipped data bit gives that bit's **column**, the pattern of the three masks that contain it. A correcting decoder flips the data bit whose column equals the syndrome; a detect-only decoder raises an alarm on any nonzero syndrome. Three check bits are inverted (the `^ 1'b1`), so the all-zero word is invalid and a fault that clears a register is caught. The Ibex documentation states the result: changes of up to three bits are always detected, and for larger changes 1 out of 128 possible differences escapes, including inverting all 32 data bits with the check bits unchanged. The 128 is $2^7$, the number of check-bit patterns, and the inverse escapes because every mask selects an even number of bits. Ibex does not correct; a mismatch raises a major alert. Its instruction cache uses a code of the same size per 32-bit word and, on an error, refetches from memory and raises a minor alert, and words on the bus carry check bits so that a corrupted load is never written to its register.

The next program runs one fault campaign against five ways of storing a 32-bit configuration register, drawn in Figure 3: unprotected, with parity, with a complemented shadow copy ([next section](#shadow)), and with Ibex's code used to detect or to correct. Every scheme faces every pattern of one to four flipped bits, the stored word cleared to 0 or set to all ones, and 100,000 random stored words. A fault is **silent** when no alarm is raised and the value read back is wrong. The listing shows each scheme's read logic.

![Five bars drawn to scale. Unprotected: 32 data bits. Parity: 32 data bits and 1 parity bit. SECDED: 32 data bits and 7 check bits. Shadow: 32 data bits and a 32-bit complemented copy. TMR: three 32-bit copies.](figures/codes.svg)

*Figure 3. The storage each scheme spends on one 32-bit register, with TMR for comparison.*

```python id="campaign-key"
def read_none(s):     return 'ok', s
def read_parity(s):   return ('alert' if par(s) else 'ok'), s & MASK
def read_shadow(s):   return ('alert' if s >> 32 != ~s & MASK else 'ok'), s & MASK
def read_detect(s):   return ('alert' if ecc(s & MASK) != s >> 32 else 'ok'), s & MASK


def read_correct(s):                      # SECDED that corrects what looks like one flip
    d, syn = s & MASK, ecc(s & MASK) ^ (s >> 32)
    if syn == 0 or bin(syn).count('1') == 1:
        return 'ok', d                    # clean, or a flipped check bit
    if syn in COL:
        return 'ok', d ^ (1 << COL[syn])  # "correct" the data bit the syndrome names
    return 'alert', d


SCHEMES = {                               # name: (stored word, bits, read logic)
    'none':   (VALUE, 32, read_none),
    'parity': (VALUE | par(VALUE) << 32, 33, read_parity),
    'shadow': (VALUE | (~VALUE & MASK) << 32, 64, read_shadow),
    'detect': (VALUE | ecc(VALUE) << 32, 39, read_detect),
    'correct': (VALUE | ecc(VALUE) << 32, 39, read_correct),
}


def silent(read, word):
    alarm, value = read(word)
    return alarm == 'ok' and value != VALUE
```

<details><summary>Full program</summary>

```python title="campaign.py"
"""One fault campaign on a 32-bit configuration register under five protections.

The register holds VALUE. Each scheme stores it with its redundancy; a fault changes the stored
bits; the read logic either raises an alert or returns a value. A fault is silent when no alert is
raised and the value returned differs from VALUE. Fault models: every pattern of k flipped bits
(k = 1 to 4, exhaustive), the whole stored word cleared to 0 or set to 1, and 100,000 random
stored words (a large uncontrolled corruption, seed 2026).
"""
import random
from itertools import combinations

MASK = (1 << 32) - 1
VALUE = 0x2000_0C1F                        # an arbitrary non-zero configuration word
# Ibex's register-file code (prim_secded_inv_39_32): one 32-bit mask per check bit,
# and the inverted variant XORs ones into check bits 1, 3 and 5 (stored bits 33, 35, 37).
M = [0x2606_BD25, 0xDEBA_8050, 0x413D_89AA, 0x3123_4ED1, 0xC2C1_323B, 0x2DCC_624C, 0x9850_5586]
INV = 0b0101010
COL = {sum(((M[r] >> i) & 1) << r for r in range(7)): i for i in range(32)}   # syndrome -> data bit


def par(x):
    return bin(x).count('1') & 1


def ecc(d):
    return sum(par(d & M[r]) << r for r in range(7)) ^ INV


def read_none(s):     return 'ok', s
def read_parity(s):   return ('alert' if par(s) else 'ok'), s & MASK
def read_shadow(s):   return ('alert' if s >> 32 != ~s & MASK else 'ok'), s & MASK
def read_detect(s):   return ('alert' if ecc(s & MASK) != s >> 32 else 'ok'), s & MASK


def read_correct(s):                      # SECDED that corrects what looks like one flip
    d, syn = s & MASK, ecc(s & MASK) ^ (s >> 32)
    if syn == 0 or bin(syn).count('1') == 1:
        return 'ok', d                    # clean, or a flipped check bit
    if syn in COL:
        return 'ok', d ^ (1 << COL[syn])  # "correct" the data bit the syndrome names
    return 'alert', d


SCHEMES = {                               # name: (stored word, bits, read logic)
    'none':   (VALUE, 32, read_none),
    'parity': (VALUE | par(VALUE) << 32, 33, read_parity),
    'shadow': (VALUE | (~VALUE & MASK) << 32, 64, read_shadow),
    'detect': (VALUE | ecc(VALUE) << 32, 39, read_detect),
    'correct': (VALUE | ecc(VALUE) << 32, 39, read_correct),
}


def silent(read, word):
    alarm, value = read(word)
    return alarm == 'ok' and value != VALUE


def campaign(stored, n, read, rng):
    row = []
    for k in (1, 2, 3, 4):                # every pattern of k flipped bits
        faults = [sum(1 << b for b in bits) for bits in combinations(range(n), k)]
        bad = sum(silent(read, stored ^ f) for f in faults)
        row.append(f"{100 * bad / len(faults):7.2f}")
    for word in (0, (1 << n) - 1):        # cleared to 0, set to all ones
        row.append(f"{'silent' if silent(read, word) else 'alert':>7}")
    words = [rng.getrandbits(n) for _ in range(100000)]
    row.append(f"{100 * sum(silent(read, w) for w in words) / len(words):7.2f}")
    return row


print("percent of faults that give a wrong value with no alert")
print("scheme  bits  1 flip 2 flips 3 flips 4 flips   clear     set  random")
for name, (stored, n, read) in SCHEMES.items():
    rng = random.Random(2026)
    print(f"{name:8}{n:4} " + ' '.join(campaign(stored, n, read, rng)))
```

</details>

```text output-of="campaign"
percent of faults that give a wrong value with no alert
scheme  bits  1 flip 2 flips 3 flips 4 flips   clear     set  random
none      32  100.00  100.00  100.00  100.00  silent  silent  100.00
parity    33    0.00  100.00    0.00  100.00  silent   alert   49.93
shadow    64    0.00    1.59    0.00    0.08   alert   alert    0.00
detect    39    0.00    0.00    0.00    1.66   alert   alert    0.77
correct   39    0.00    0.00   59.79    1.66  silent   alert   31.20
```

Parity catches all odd patterns and none of the even ones, a cleared word passes because zero has even parity, and about half of the random words pass by chance. The detect-only row is Ibex's choice: nothing up to three flips gets through, 1366 of the 82,251 four-flip patterns are themselves code words (1.66%), and 0.77% of random words pass, close to the predicted $1/128 = 0.78\%$.

The correcting row shows what correction costs when faults are not single. In 5464 of the 9139 triple flips the syndrome looks like a single flip, the decoder "repairs" a fourth bit, and the register comes back wrong with no alarm. A cleared register gives the syndrome 0x2A (the recomputed check bits of a zero word are just the three inverted bits, 0101010), which is the column of data bit 6, so it reads back as 0x40 without an alarm. A random word passes when its syndrome is zero, one check bit or one of the 32 data columns, $(1 + 7 + 32)/128 = 31.25\%$ of syndromes, matching the 31.20% measured. Correction suits rare random upsets, where one flip is by far the likeliest event; against an attacker it hides faults, as the replay voter did.

Codes protect bits that are stored or moved. A wrong value computed by the ALU is encoded correctly and passes every check, as the [lab's parity extension](/lab-fault-campaign-on-the-pmp-checker#parity) showed, which is why Ibex pairs codes on its memories with lockstep on its logic. A code also depends on the layout: if one laser spot can reach two adjacent bits of a word, interleaving the bits of different words keeps the damage to one bit per word. The [PMP snapshot engine](/pmp-in-practice-reconfiguration-and-limits#snapshot-engine) protects stored configurations with a two-dimensional parity code.

> [!DEEPER] Going deeper
>
> **Product codes and the rectangle.** A two-dimensional parity code is a product code: row parity has distance 2, column parity has distance 2, and the product has distance $2 \times 2 = 4$, counting flips of data bits. The smallest undetected pattern is four flips at the corners of a rectangle, which leave every row and column with an even number of flips. The snapshot-engine paper also stores each column's count of ones modulo 4 or 8 and claims distance 8 or 16. A rectangle still escapes if, in each of its two columns, one corner flips from 0 to 1 and the other from 1 to 0: each column's count of ones is then unchanged, modulo anything. Against an attacker who can choose the corners, the larger column counts add nothing; they only make a random four-bit fault less likely to escape.
>
> **Parity cells count too.** The distance-4 figure assumes only data bits flip. If the stored row and column parity bits can also be hit, a data bit together with its own row and column parity bits (three flips) escapes, because nothing protects the parity bits.

<Quiz id="q4" />

<Quiz id="q5" />

## Shadow registers: a complemented copy {#shadow}

Between a second core and 7 check bits lies a middle path for the few registers that matter most: keep a second copy of just those. Ibex can do this for `mstatus`, `mtvec`, its control register `cpuctrl`, and the PMP registers `pmpcfg` and `pmpaddr`. The copy stores the **complement** of the value, the two are compared on every cycle, and a mismatch raises the internal major alert. With the full security option set, Ibex leaves these shadow CSRs off because lockstep already covers the same registers.

Why the complement? Take a configuration byte 0x0F whose shadow holds 0xF0, and suppose a fault clears both to 0x00, as a glitch on a shared reset line or a laser spot over both could. The check compares 0x00 with the complement of 0x00, which is 0xFF, and raises the alarm. A plain copy would also read 0x00, agree, and pass. Because the two copies never legitimately hold the same value, any fault that pushes both toward the same value is caught. What escapes is the same bit flipped in both copies, which preserves the relation: the campaign's 1.59% of double flips, 32 of the 2016 possible pairs.

![Two panels. Top: writing. The first write of 0x0F stores the complement 0xF0 in the staged copy; the second write matches and commits 0x0F; a second write that differs raises an update error. Bottom: checking. After a fault clears both copies to 0x00, the check compares 0x00 with the complement of 0x00, which is 0xFF, finds a mismatch and raises a storage error, a fatal alert.](figures/shadow-register.svg)

*Figure 4. A shadowed register in OpenTitan's style: two writes to commit a value, and a stored complement compared on every cycle.*

OpenTitan adds a write protocol. A shadowed register must be written twice. The first write puts the complement of the new value into a staged copy and leaves the committed value, the one the hardware uses, unchanged. The second write commits only if it matches; otherwise an **update error** is signalled, which may be a software mistake and is not fatal. After that the copies are compared continuously, and any mismatch is a **storage error**, which is fatal and goes straight to the alert handler. One glitched write therefore cannot change a shadowed register, and a register that later changes on its own is reported. The cost is a second register and a comparator, more storage than any code but almost no delay. The [next chapter](/fault-countermeasures-in-software#hardened-booleans) carries the idea of widely separated encodings into software as hardened booleans.

<Quiz id="q6" />

## Sensors: detecting the injection itself {#sensors}

Redundancy notices a fault after it has changed a value. A sensor watches for the conditions an injection needs and can raise the alarm even when the disturbance hits nothing. The common kinds follow the techniques:

- **Voltage monitors** compare the supply with a reference; a brown-out detector is the slow form, a glitch detector the fast one.
- **Clock monitors** check the frequency and that no single cycle is too short.
- **Timing sensors** run a deliberately slower replica of a critical path and alarm when it misses the clock edge, as sized in [the timing-violation chapter](/why-faults-happen-timing-violations#defences).
- **Light sensors** are photodiodes spread over the die.
- **Temperature sensors** catch heating or cooling outside the rated range.
- An **active shield** is a mesh of wires in the top metal layer carrying changing patterns, so cutting or bridging it to reach the logic is detected.

OpenTitan's analog sensor top produces 11 alert events, from countermeasures such as the active shield, a clock glitch detector, a voltage glitch detector and a temperature sensor. Each event is a differential pair of wires, so a single fault cannot tie it to 0 or 1. A sensor controller turns each event into an alert, and software marks each one recoverable or fatal: a recoverable event is logged and acknowledged, while a fatal one is never acknowledged and keeps firing until the chip escalates. The boot ROM checks all sensor alerts before it hands over to the next stage.

### A clock monitor, and what it cannot see {#clock-monitor}

OpenTitan's clock manager counts each clock against a slow, independent always-on clock. In its documented example a 24 MHz clock is counted over each period of a 200 kHz reference, giving $24\,000\,000 / 200\,000 = 120$ edges per window. The clocks are not synchronised, so the count may be off by one, and the smallest visible error is $1/120 = 0.83\%$. The program models this monitor, alarming outside 119 to 121 edges, beside a **glitch detector** that flags any clock phase shorter than a 15 ns delay line; the nominal half period is 20.8 ns.

```python title="sensors.py"
"""A clock frequency monitor and a clock glitch detector watching the same clock."""

REF, NOM = 5000.0, 1000 / 24             # 200 kHz reference window and 24 MHz clock period (ns)


def check(periods, short=15.0):
    """Count clock edges per reference window (alarm outside 119..121) and flag any
    half-period shorter than the detector's delay line (`short` ns)."""
    t, edges = 10.0, []                  # first edge 10 ns after a window starts
    for p in periods:
        edges.append(t)
        t += p
    counts = [sum(w * REF <= e < (w + 1) * REF for e in edges) for w in range(4)]
    freq = any(c < 119 or c > 121 for c in counts)
    glitch = any(p / 2 < short for p in periods)
    return counts, freq, glitch


base = [NOM] * 600
cases = {'nominal': base, 'one short cycle': base[:250] + [NOM / 2] + base[251:],
         'ten short cycles': base[:250] + [NOM / 2] * 10 + base[260:],
         '25 MHz clock': [40.0] * 600, '24.1 MHz clock': [1000 / 24.1] * 600}
for name, periods in cases.items():
    counts, freq, glitch = check(periods)
    print(f"{name:17} counts {counts}  frequency alarm {freq!s:5}  glitch alarm {glitch}")
```

```text output-of="sensors"
nominal           counts [120, 120, 120, 120]  frequency alarm False  glitch alarm False
one short cycle   counts [120, 120, 121, 120]  frequency alarm False  glitch alarm True
ten short cycles  counts [120, 120, 125, 120]  frequency alarm True   glitch alarm True
25 MHz clock      counts [125, 125, 125, 125]  frequency alarm True   glitch alarm False
24.1 MHz clock    counts [121, 120, 121, 120]  frequency alarm False  glitch alarm False
```

A single short cycle, which is what a clock-glitch attack uses, moves one window's count from 120 to 121, inside the tolerance. The frequency monitor notices only ten short cycles in one window or a uniformly fast clock. The glitch detector catches the single short cycle but is blind to a clock that is 4% fast, since every phase is still longer than its delay line. A 24.1 MHz clock, 0.42% fast, passes both. The two sensors cover different attacks, so a chip needs both.

### Where to put light sensors {#light-sensors}

A light sensor sees a laser only if the spot lands near it. Suppose a sensor responds to a spot whose centre falls within $R = 10$ µm, and sensors sit on a square grid of pitch $s$. Each cell of area $s^2$ holds one sensor's circle, so for $s \ge 2R$ the fraction of spot positions seen is

$$
f = \frac{\pi R^2}{s^2}.
$$

At $s = 20$ µm that is 78.5%, at 40 µm 19.6% and at 80 µm 4.9%. Full coverage needs the circles to reach every cell's centre, which happens when $s \le R\sqrt{2} = 14.1$ µm. A 14 µm pitch means $(1000/14)^2 = 5102$ sensors per square millimetre of logic; 80 µm needs only 156 and sees one spot in twenty.

![A square patch of die with nine light sensors on a grid, each surrounded by a dashed circle of radius R. One laser spot lies inside a circle and is detected; another lies in the gap between four circles and is missed. Labels give the pitch s and the radius R.](figures/light-sensors.svg)

*Figure 5. Light sensors on a grid of pitch s, each seeing spots within R of it. Closing the gaps needs s at most R√2.*

This is the general weakness of sensors: they protect the place and the medium they were designed for. An attacker who knows the layout aims between them, uses a technique they do not sense, or stays under their threshold, with a glitch shorter than the response time or a dip just above the trip point. Trip points are set by trading false alarms across manufacturing variation and temperature against misses, and a timing sensor must track the real paths in every corner. Sensors are cheap and cost no time, which is why secure designs combine them with redundancy.

<Quiz id="q7" />

## What each countermeasure misses, and what it costs {#costs}

The families fail in different ways, which is why secure chips combine them.

| Countermeasure | Notices | Misses |
|---|---|---|
| DCLS | any fault reaching an output of one core | common-mode faults without offset, a faulty comparator, a stopped clock |
| TCLS | corrects one faulty core | two cores failing the same way |
| Temporal Lockstep | pipeline transients, corrected | permanent faults, faults lasting both runs, voter faults |
| Replay with vote (CVA6) | divergent replays, bad writes | faults before capture, identical faults in two replays |
| Parity | odd numbers of flips | even numbers of flips; computing errors |
| SECDED, detect only | up to 3 flips, most larger changes | 1 in 128 large changes; computing errors |
| Shadow complement | faults moving both copies the same way | the same bit flipped in both copies |
| Sensors | injection conditions where they sit | spots between sensors, techniques they do not sense |

The reported costs come from each source's own platform, so they compare best within a row:

| Countermeasure | Reported cost |
|---|---|
| DCLS | +129% area (Ibex) |
| TCLS | +220% area (Ibex) |
| Temporal Lockstep | +86% area, 1.9× time |
| Replay with vote (CVA6) | +13.7% LUTs, −24% clock |
| Parity | 1 bit per word |
| SECDED, detect only | 7 bits per 32 |
| Shadow complement | a second register |
| Sensors | small area, no time |

To compare the register-level schemes on equal terms, the campaign's register was written in SystemVerilog in each form, with a clock, a reset, a write enable and an error output, and synthesised with Yosys to generic cells (relative counts only):

| Version | Flip-flops | Other cells |
|---|---|---|
| plain | 32 | 0 |
| parity | 33 | 63 |
| SECDED, detect only | 39 | 177 |
| shadow complement | 64 | 95 |
| TMR as written | 32 | 0 |

SECDED adds only 7 flip-flops but the most logic, because the check bits are computed on every write and recomputed on every read through XOR trees. The shadow copy doubles the storage, and its logic is the inverters and a comparator. The last row needs explaining. The TMR register was written as three registers with the same inputs, and the synthesis tool merged them into one, removed the voter, and tied the error output to 0, because it could prove the copies always equal. Redundant logic survives synthesis only when it is marked for the tools to keep, which is why OpenTitan builds such structures from dedicated primitives.

Boulifa, Di Natale and Maistri's 2025 review of countermeasures in processors (Information, MDPI) groups published defences into those built on [encrypting the code](/hardware-cfi-monitors#encrypted-code), on spatial redundancy in the microarchitecture, and on signatures over the executed code. Nearly every scheme in its comparison pays noticeably in area, clock frequency or execution time; one control-signal duplication scheme, SCI-FI, costs 6.5% area and 17.5% execution time. The review warns that duplicating or triplicating operations does not stop electromagnetic pulses that skip several consecutive instructions, which Elmohr, Liao and Gebotys observed on a 320 MHz RISC-V processor.

## A last exercise: protecting a PMP configuration {#exercise}

A small RV32 core has 16 PMP regions, configured by 16 `pmpaddr` registers and 4 `pmpcfg` registers of 32 bits each. The threat is an attacker with a voltage glitcher and a laser who wants a wrong allow, and you may add redundancy to these registers only. Compare the storage cost of a detect-only SECDED code on every register with that of a complemented shadow copy, and say what each misses.

> [!SOLUTION] Show solution
>
> 1. The configuration is $16 + 4 = 20$ registers, $20 \times 32 = 640$ bits.
> 2. SECDED adds 7 check bits per register:
>
>    $$20 \times 7 = 140 \text{ bits}, \qquad \frac{140}{640} = 21.9\%.$$
>
> 3. A shadow copy adds another 640 bits, 100% more storage, plus a 640-bit comparator.
> 4. Misses: SECDED detects every fault of up to three bits in one register and all but 1 in 128 larger changes, but lets through a change that inverts all 32 data bits and leaves the check bits alone. The shadow copy detects any fault that pushes both copies the same way, such as clearing both or setting both, but misses the same bit flipped in both copies, which a laser aimed at two places can do; inverting both copies completely is that case in every bit.
> 5. Neither covers a skipped write: if the glitch skips the instruction that writes `pmpaddr`, the register keeps a valid old value with valid check bits. That needs a read-back check or a [duplicated write](/fault-countermeasures-in-software#duplication) in software, as in the next chapter, or a stored snapshot to compare against. Both schemes must also drive an alert that escalates.

<Quiz id="q8" />

## Sources {#sources}

- Tedeschi, Nadalini, Tortorella, Grillotti, de Ambroggi, Guidetti, Benini and Rossi, "Temporal Lockstep: Low-Cost Resilient Design for Microcontroller-Class RISC-V Processors", IEEE Access, 2026.
- Boulifa, Di Natale and Maistri, "Countermeasures Against Fault Injection Attacks in Processors: A Review", Information, 2025.
- Quénéhervé, doctoral thesis on fault injection attacks against the memory isolation of embedded RISC-V processors and countermeasures based on hardware instruction replay, 2026.
- Nasahl and Mangard, "SCRAMBLE-CFI: Mitigating Fault-Induced Control-Flow Attacks on OpenTitan", Great Lakes Symposium on VLSI, 2023.
- Larmann, Aljuffri, Marotzke, Garza, Hamdioui and Taouil, "The PMP Snapshot Engine: Fast and Fault-Resilient PMP Reconfiguration for RISC-V", DATE, 2026.
- lowRISC, Ibex documentation: Security Features and Instruction Cache.
- OpenTitan documentation: analog sensor top, sensor controller, clock manager, and shadowed registers in the register tool.
