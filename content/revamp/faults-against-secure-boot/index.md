---
title: "Faults Against Secure Boot and Glitch Protections: Published Cases and Hardened Boot Code"
slug: "faults-against-secure-boot"
date: "2026-12-24"
updated: "2026-12-24"
description: "A boot ROM decides once whether to run an image, and a glitch at that moment can change the answer. This chapter follows two published bypasses, one through a corrupted copy length and one through four chained glitches, and measures naive, duplicated and hardened boot code under simulated faults."
tags: [hardware-security, fault-injection, secure-boot, voltage-glitching, multi-fault, hardened-code, random-delays, trustzone-m]
series: "hardware-security"
series_order: 131
teaches: [hws-boot-glitch-targets, hws-multi-glitch, hws-hardened-boot-code]
mentions: [hws-verified-boot, hws-secure-boot-pitfalls, hws-instruction-skip-model, hws-multiple-faults, hws-hardened-booleans, hws-control-flow-counters, hws-glitch-and-light-sensors, hws-campaign-design]
prerequisites: [faults-against-pmp-and-isolation]
merged_from: []
---

A secure boot ROM verifies the signature of the next stage and then makes one decision: run the image or refuse it. The [secure boot chapter](/secure-boot-and-chains-of-trust) built the chain of checks and listed the software mistakes that break it. This chapter is about the physical route: a glitch on the supply voltage or the clock at the moment the decision is made. The [previous chapter](/faults-against-pmp-and-isolation) aimed faults at [the writes that configure memory protection](/faults-against-pmp-and-isolation#skip-vs-corrupt). Boot code is an even more convenient target, because it runs the same instructions at the same time after every reset, and the attacker can retry as often as the board can be power-cycled.

The chapter follows two published cases. In the first, a boot ROM that repeats its checks was bypassed with a single fault on a data value that no check covered. In the second, a hardware protection that detects any single skipped write was defeated with four faults in one run. Between them, a toy boot routine simulated in Python shows which faults bypass a naive check, a repeated check and a hardened one, and how much random delays help. Every rate from the toy machine is simulated, and every rate from the papers is the authors' measurement.

**Prerequisites:** [fault models](/fault-models) for the [instruction-skip model](/fault-models#instruction-skip) and [multiple faults](/fault-models#multiplicity), and the [steps of a verified boot](/secure-boot-and-chains-of-trust#one-stage).

## Where boot code decides {#decision-points}

A verified boot looks like one check, but the code makes several decisions before and after the signature is verified, and each one is a place where a fault can change the outcome. Figure 1 marks them on a typical boot ROM path.

1. **Is secure boot enabled?** The ROM reads a fuse word that says whether to verify at all, because development parts must boot unsigned code. A fault that makes this read return 0, or that sends the branch on it the wrong way, skips every check that follows.
2. **Header fields.** Before the signature can be checked, the ROM reads lengths and offsets from the image header to find the code and the signature. These bytes come from the attacker, and a corrupted length turns a copy into a buffer overflow.
3. **The hash comparison.** The ROM hashes the image and compares the digest with the one in the signed header, usually in a loop over words. A fault that ends the loop early makes two different digests compare equal.
4. **The signature result.** The verifier returns a value and the caller branches on it. This is the decision most people picture.
5. **Version and key checks.** [Anti-rollback counters](/secure-boot-and-chains-of-trust#anti-rollback) and [key revocation](/secure-boot-and-chains-of-trust#fuses) add more comparisons, each with its own branch.
6. **The jump.** The entry address comes from the header, and a fault on the register that holds it sends execution somewhere else.

![A vertical flow of six boxes for a boot ROM: read the secure-boot fuse, copy and parse the header, hash the image and compare digests, verify the signature, check version and key slot, jump to the entry point. A red marker beside each box names what one fault does there: the fuse reads as 0 and all checks are skipped; a length is wrong and the copy overflows; the compare loop ends early; the result branch goes the wrong way; the version check is skipped; the entry register points elsewhere.](figures/boot-decisions.svg)

*Figure 1. The decisions on a boot path. Each one ends in a branch or uses a value that a single fault can change.*

Faults in boot code are usually described with two effects from the [fault models chapter](/fault-models#instruction-skip): an instruction that has no effect, called a skip, and a conditional branch that goes the wrong way. A skipped load leaves whatever the register held before, which after reset is often 0. An encoding in which 0 means "valid" or "disabled" is therefore the easiest kind to hit.

To count these effects we use a toy machine in Python that runs a handful of RISC-V-like instructions on named memory words. Each instruction takes one cycle. A fault in a cycle cancels the instruction that runs in that cycle, except that a conditional branch goes the other way instead. A run ends in one of five outcomes: `boot` (the image runs), `refuse`, `detect` (the code noticed the attack and raised an alarm), `overflow` (a copy longer than its 16-byte buffer) or `crash` (execution ran past the end of the routine, which counts as a failed boot). The routine below is the naive decision, written the way a compiler might translate `if (!sb_on || verify() == 0)` followed by a boot.

```python title="naive_boot.py"
# A naive boot decision under single faults (simulated on the toy machine in bootvm.py).
from bootvm import run

NAIVE = """
      lw   t0, sb_enabled     # fuse word: is secure boot on?
      beqz t0, go             # off: boot without checking
      lw   a0, verify_ret     # the verifier's result: 0 means valid
      bnez a0, stop
go:   boot
stop: fail
"""
BAD = {'sb_enabled': 1, 'verify_ret': 1}     # secure boot on, signature bad
GOOD = dict(BAD, verify_ret=0)

print('no fault:', run(NAIVE, GOOD)[0], 'for a valid image,', run(NAIVE, BAD)[0], 'for a bad one')
outcome, trace = run(NAIVE, BAD)
for c, instr in enumerate(trace):
    print(f'fault in cycle {c}  {instr:<22} -> {run(NAIVE, BAD, faults={c})[0]}')
```

```text output-of="naive_boot"
no fault: boot for a valid image, refuse for a bad one
fault in cycle 0  lw t0, sb_enabled      -> boot
fault in cycle 1  beqz t0, go            -> boot
fault in cycle 2  lw a0, verify_ret      -> boot
fault in cycle 3  bnez a0, stop          -> boot
fault in cycle 4  fail                   -> crash
```

Four of the five single faults boot the bad image. Skipping the fuse load leaves 0 in `t0`, which reads as "secure boot off". Skipping the result load leaves 0 in `a0`, which reads as "valid". Either branch, sent the wrong way, falls into `boot`. Only the fault on `fail` does not help the attacker, and even that one leaves the core running past the end of the routine. A single-fault attacker needs to hit just one of four cycles.

<details><summary>Full program</summary>

```python title="bootvm.py"
"""A toy boot ROM machine with a skip-or-flip fault model. Everything here is simulated.

A routine is RISC-V-like assembly text. Each executed instruction takes one cycle; `delay` takes one
cycle plus the next value from `delays`. A fault at cycle c hits the instruction running in that cycle:
a conditional branch goes the other way, and any other instruction has no effect (it is skipped).
Execution starts at the label `entry` if there is one. Registers start at 0 unless `regs` gives
them a value; values are 32-bit words.
A run ends in boot (the image runs), refuse (fail), detect (trap), overflow (a copy longer than the
16-byte buffer) or crash (execution ran past the last instruction).
"""
from collections import Counter
from functools import lru_cache
from itertools import combinations

BUF, MASK = 16, 0xFFFFFFFF
BRANCH = {'beq': lambda a, b: a == b, 'bne': lambda a, b: a != b,
          'beqz': lambda a, b: a == 0, 'bnez': lambda a, b: a != 0,
          'bltu': lambda a, b: a < b}
END = {'boot': 'boot', 'fail': 'refuse', 'trap': 'detect'}


@lru_cache(maxsize=None)
def parse(src):
    prog, labels = [], {}
    for line in src.splitlines():
        line = line.split('#')[0].strip()
        if ':' in line:                          # a label, maybe followed by an instruction
            label, line = line.split(':')
            labels[label.strip()] = len(prog)
            line = line.strip()
        if line:
            op, *args = line.replace(',', ' ').split()
            prog.append((op, tuple(args), ' '.join(line.split())))
    return tuple(prog), labels


def run(src, mem, regs=None, faults=(), delays=()):
    """Return (outcome, trace); trace[c] is the instruction that ran in cycle c."""
    prog, labels = parse(src)
    regs, delays, trace, pc = dict(regs or {}), list(delays), [], labels.get('entry', 0)
    val = lambda x: regs.get(x, 0) if x[0].isalpha() else int(x, 0) & MASK
    while pc < len(prog):
        op, a, text = prog[pc]
        pc += 1
        hit = len(trace) in faults
        trace.append(text)
        if op == 'delay':                        # spins for a random number of cycles
            d = delays.pop(0) if delays else 0
            trace += [] if hit else ['(delay)'] * d
        elif op in BRANCH:
            if BRANCH[op](val(a[0]), val(a[1]) if len(a) == 3 else 0) != hit:
                pc = labels[a[-1]]
        elif hit:
            continue
        elif op == 'j':
            pc = labels[a[0]]
        elif op in ('li', 'lw', 'addi', 'xori'):
            v = {'li': lambda: val(a[1]), 'lw': lambda: mem[a[1]],
                 'addi': lambda: val(a[1]) + val(a[2]), 'xori': lambda: val(a[1]) ^ val(a[2])}[op]()
            regs[a[0]] = v & MASK
        elif op == 'copy':
            if val(a[0]) > BUF:
                return 'overflow', trace
        elif op in END:
            return END[op], trace
    return 'crash', trace


def campaign(src, mem, regs, k, n, delays=()):
    """Inject k faults at every set of k distinct cycles among 0..n-1; count the outcomes."""
    out = Counter()
    for cycles in combinations(range(n), k):
        out[run(src, mem, regs, set(cycles), delays)[0]] += 1
    return out
```

</details>

<Quiz id="q1" />

## A published case: one corrupted copy length {#esp32-case}

In January 2024 the security researcher Courk published, on his blog, a fault-injection bypass of secure boot on two RISC-V microcontrollers, the Espressif ESP32-C3 and ESP32-C6, a case the secure boot chapter [previewed](/secure-boot-and-chains-of-trust#pitfalls) after laying out [the ESP32-C6 boot chain](/secure-boot-and-chains-of-trust#esp32-c6). It is a blog post rather than a peer-reviewed paper, and it reports no success rates, but it is the clearest public account of why repeated checks were not enough.

**Threat model.** The attacker holds the board, can pull the chip's core supply down for a moment (a voltage glitch), and can write chosen bytes into the first blocks of the external flash from which the chip boots. Secure boot is enabled, so the ROM refuses any bootloader without a valid signature. The goal is to run the attacker's own code anyway.

**Why the obvious targets failed.** The author first considered a time-of-check to time-of-use attack and found the ROM immune to it: it copies the whole bootloader into internal RAM, verifies that copy and runs that copy. The decision itself is protected against single faults. Functions with names such as `check_condCOUNTER` re-verify the secure boot state and the validation result many times, and the author judged that glitching all of them in one boot was highly unlikely.

**The data target.** He then looked for a single instruction whose corruption has a large effect, and found one before any of the checks. While parsing the image header, the ROM copies the first few bytes of flash into a small buffer on the stack, and the length of that copy is loaded as the constant 8. With a glitch at the right moment the register sometimes held 0x208 instead, so the copy moved $\mathtt{0x208} - \mathtt{0x8} = \mathtt{0x200} = 512$ bytes more than intended, all of them from flash the attacker had written. On the ESP32-C6 the oversized copy reached the saved return address of the function directly. On the ESP32-C3 it fell short, but it overwrote a pointer that a later copy used as its destination, and that second copy wrote the return address. In both cases the function returned into the attacker's bytes, and the author reports that his code ran after a couple of minutes of glitching attempts.

**Response.** The author reported the work to Espressif, which published a security advisory on 8 January 2024, the day the post appeared. Code in mask ROM cannot be changed in chips that are already made, which is why a weakness in ROM code is so costly.

The repeated checks did the job they were designed for. The attacker went around them by corrupting a value that the checks did not cover and that was used before any check ran. Hardening a decision protects that decision only. Every value that steers control flow or memory writes before the decision needs the same protection, and header parsing is the largest such region.

<Quiz id="q2" />

## Repeated checks in the model {#repeated-checks}

The toy machine shows the same structure. The routine below repeats the signature check three times, so that a fault on one check is caught by the next, and before the checks it copies an 8-byte header into a 16-byte buffer. Earlier code has left 0x208 in register `a2`, a value chosen to echo the published case. The program injects every set of one, two and three faults into the cycles of a good boot and counts the outcomes.

```python title="duplicated.py"
# The check repeated three times, plus a header copy, under 1, 2 and 3 faults (simulated).
from itertools import combinations
from bootvm import run, campaign

DUP = """
      li   a2, 8              # the header copy moves 8 bytes
      copy a2                 # into a 16-byte buffer on the stack
      lw   a0, verify_ret     # the check, three times (0 means valid)
      bnez a0, stop
      lw   a0, verify_ret
      bnez a0, stop
      lw   a0, verify_ret
      bnez a0, stop
      boot
stop: fail
"""
START = {'a2': 0x208}                       # earlier code left 0x208 in a2
BAD, GOOD = {'verify_ret': 1}, {'verify_ret': 0}
n = len(run(DUP, GOOD, START)[1])           # the window: cycles of a good boot
print('window:', n, 'cycles')
for k in (1, 2, 3):
    print(f'{k} fault(s):', dict(sorted(campaign(DUP, BAD, START, k, n).items())))
boots = [c for c in combinations(range(n), 3) if run(DUP, BAD, START, set(c))[0] == 'boot']
print('3 faults that boot:', boots)
```

```text output-of="duplicated"
window: 9 cycles
1 fault(s): {'crash': 1, 'overflow': 1, 'refuse': 7}
2 fault(s): {'crash': 7, 'overflow': 7, 'refuse': 22}
3 fault(s): {'boot': 4, 'crash': 22, 'overflow': 21, 'refuse': 37}
3 faults that boot: [(2, 4, 6), (2, 4, 7), (2, 5, 7), (3, 5, 7)]
```

No single fault boots the bad image, because a skipped or inverted check is caught by the next one. One fault still wins: skipping `li a2, 8` leaves 0x208 in `a2`, and the copy overflows. Two faults are not enough to pass three checks either. Three faults are, and 4 of the 84 three-fault sets boot. Inverting all three branches is one of them. Skipping all three loads is another, because `a0` then keeps its reset value 0, which means "valid"; the other two mix skipped loads and inverted branches. Repeating the check raised the number of faults the decision needs from one to three, and the copy still falls to one.

<Quiz id="q3" />

## Multiple glitches against duplicated writes {#multi-glitch}

A repeated check assumes that the attacker injects one fault per boot. In 2023, Saß, Mitev and Sadeghi showed at USENIX Security how weak that assumption is. They built a voltage-glitching platform that injects several faults in one run and used it to disable TrustZone-M on NXP microcontrollers whose protections were designed to detect any single fault.

**The target.** [TrustZone-M](/trustzone-m) splits an Armv8-M microcontroller into a Secure and a Non-secure world, and the [SAU](/trustzone-m#attribution) assigns each address to one of them. NXP's LPC55S6x and RT6xx families add a Secure AHB Controller, which checks every bus access against its own tables. NXP protects the register that enables it with what it calls Duplicate Registers: every security-critical register has a twin, the firmware writes both in sequence, and the hardware flags any difference between them. A single skipped write leaves the two copies different and is detected, which the [Ibex shadow copy](/faults-against-pmp-and-isolation#defences), filled by one write, cannot do. The Secure firmware configures all of this at start-up, the one-time write that [Nashimoto and colleagues](/faults-against-pmp-and-isolation#nashimoto) argued their per-switch attack would not reach, and then hands control to the Non-secure world with the `BXNS` instruction, after a pair of shift instructions, `LSRS` and `LSLS`, has cleared the lowest bit of the target address.

**Four targets in one run.** To let Non-secure code reach Secure memory, four things must fail in the same run: the write that enables the SAU, the write to the AHB controller's original enable register, the write to its duplicate, and the shift pair before `BXNS`. Each one alone is caught. The SAU and the AHB controller check every access one after the other, so disabling one of them is caught by the other. Skipping only the original or only the duplicate write is flagged by the comparison. Skipping both writes in the same run is what defeats the countermeasure: both copies keep their reset value, they agree, and the comparison sees nothing wrong. Skipping the shift pair leaves the lowest address bit set, so `BXNS` does not switch to the Non-secure state, and the code meant to run as Non-secure keeps running as Secure.

**The platform.** Their platform, μ-Glitch, is an FPGA design that waits for one trigger and then fires a chain of glitches on the chip's supply, each with its own offset and width. It runs at 20 times the clock frequency of the target, which gives fine control over where each glitch lands. An earlier step in glitch hardware came from Bozzato, Focardi and Palmarini (TCHES 2019), who replaced the usual crowbar transistor with a digital-to-analog converter that shapes the glitch as an arbitrary waveform. That made glitches more repeatable across boards and let them work against chips with brown-out detection; the paper mentioned multiple faults but did not evaluate them.

**Results.** The authors made a million attempts with the best parameters they had found, twice, and report the average fraction of attempts that hit the first one, two, three and all four targets. Figure 2 plots the rates. In their table the complete attack succeeds in 0.0000003 of attempts, but their text gives 0.0003%, which is $3 \times 10^{-6}$, ten times more. The text also says that a million attempts took a day and a half, with one success about every half day. Only the text's rate fits that: $10^{6} \times 3 \times 10^{-6} = 3$ successes in 36 hours is one every 12 hours, whereas the table's rate would give one every 120 hours. This chapter uses $3 \times 10^{-6}$.

![A bar chart on a logarithmic axis of success per attempt against the number of targets hit in one run. One target, the SAU: 0.451. Two targets: 0.0251. Three targets: 0.0023. All four: 0.000003, with a note that the paper's table prints 0.0000003.](figures/mu-glitch-rates.svg)

*Figure 2. Reported success per attempt as targets are added, from Saß, Mitev and Sadeghi. Each added target multiplies the rate by a factor below 1, but the product never reaches 0.*

A rate of three in a million sounds negligible. The point of the experiment is that an automated setup makes a million attempts in a day and a half, and boot code gives the attacker unlimited tries unless the chip counts them. The same figures say how much counting would have helped. Every attempt that disabled the SAU and the AHB controller but missed the duplicate left the two copies different, which the hardware detects. That happened in $0.0251 - 0.0023 = 0.0228$ of attempts, about 22,800 per million, or roughly 7,600 detected attempts for each success. A chip that stopped booting for good after a handful of detections would have ended the campaign long before it succeeded. Detection without a lasting response only tells the attacker which glitches to adjust.

Two side results matter for defenders. Two successive instructions were easier to defeat with one wide glitch (24% success) than with two narrow ones (15%) in their test, so placing two checks next to each other does not force two faults. And a sampling brown-out detector that caught a 400 ns glitch missed a pair of narrower glitches, 170 ns and 140 ns wide and 100 ns apart, that had the same effect on the program. With a subset of the four targets, the attack also disabled TrustZone-M on STMicroelectronics STM32L5 and Atmel SAML11 parts. The authors disclosed the work to NXP before publication.

<Quiz id="q4" />

<Quiz id="q5" />

## Finding the timing of several glitches {#parameter-search}

The hard part of a multi-fault attack is the search for timing. Each glitch has an offset after the trigger and a width. If one glitch needs a search over 200 offsets, two glitches searched together need $200^{2} = 40{,}000$ combinations, and each further glitch multiplies the count by 200 again. Saß and his co-authors avoid the product with a search in four steps. It needs one condition: the attacker can tell which targets a run has hit, a partial success. That is possible on a cooperative setup, an identical board running firmware the attacker can program and instrument, whose timing matches the target.

1. **Sweep.** Inject one glitch per run across the whole window and record, for each target $n$, the absolute offset $A_n$ and the width $W_n$ that hit it. One pass finds every target, so this step costs as many runs as the window has offsets, however many targets there are.
2. **Translate.** The platform schedules each glitch after the end of the previous one, so the offsets are made relative: $R_0 = A_0$ and $R_n = A_n - (A_{n-1} + W_{n-1})$.
3. **Widen.** A glitch disturbs the timing of what follows it, so each relative offset becomes an interval of $\pm\Psi$ cycles around $R_n$.
4. **Combine.** Try every combination of the widened offsets, with all glitches in one run, and keep the combinations that hit every target.

For a worked example with two targets, suppose the sweep finds the first at $A_0 = 100$ with width $W_0 = 10$, and the second at $A_1 = 150$ with width $W_1 = 8$. Then

$$
\begin{aligned}
R_0 &= A_0 = 100,\\
R_1 &= 150 - (100 + 10) = 40.
\end{aligned}
$$

With $\Psi = 3$, each offset has $2 \times 3 + 1 = 7$ candidates, so the last step tries $7 \times 7 = 49$ combinations. Adding the 200 runs of the sweep gives 249 runs, about 161 times fewer than the 40,000 of the joint search. For four glitches the same steps cost $200 + 7^{4} = 2{,}601$ runs against $200^{4} = 1.6 \times 10^{9}$.

![A timeline starting at a trigger at cycle 0. The first glitch, a dip in the supply, starts at A0 = 100 and lasts W0 = 10 cycles, ending at 110. The second starts at A1 = 150 and lasts 8 cycles. An arrow from 110 to 150 is labelled R1 = 40. A shaded band of plus or minus 3 cycles around each start shows the widened interval, 7 candidates each.](figures/multi-glitch-timeline.svg)

*Figure 3. Absolute offsets from the sweep, the relative offset R1 that the platform schedules, and the widened intervals tried together.*

In their measurements, four separate searches for the four-target attack all finished within a 24-hour limit, while a conventional exhaustive search finished within that limit in only one of four tries. The search works because the targets sit at the same offsets after the trigger in every run. Random delays attack exactly that assumption.

<Quiz id="q6" />

## Hardened boot code {#hardened-boot}

Hardened boot code combines several patterns, each aimed at one of the weaknesses seen so far. The general techniques are the subject of [software countermeasures](/fault-countermeasures-in-software); here they are applied to the boot decision.

- **No exploitable default.** "Valid" is a word such as 0x5A3C and "invalid" a different word such as 0xA5C3, and 0, the value a skipped load or a cleared register leaves, means neither. The two words differ in all 16 low bits, so no small corruption turns one into the other. These are [hardened booleans](/fault-countermeasures-in-software#hardened-booleans).
- **Redundant checks with distinct encodings.** The verifier writes its result twice, once as the word and once as its complement, and the checks read different copies with different instructions.
- **Disagreement is an attack.** If an earlier check passed and a later one fails, something changed in between, so the code raises an alarm instead of a plain refusal. Alarms are counted in non-volatile memory, such as fuses or one-time-programmable words, and after a few the chip stops booting or erases its secrets.
- **Only a taken branch boots.** The last check branches to the boot code only when the result equals the valid word. Every fall-through path leads to a refusal or an alarm, and the boot instruction sits where no fall-through can reach it.
- **Bounds before copies.** Every length read before verification is checked against its buffer, as many times as the decision itself is checked.
- **A flow counter.** A register advanced by fixed steps after each check must hold the expected sum before the last check, the [step counter](/fault-countermeasures-in-software#flow-counters) technique.
- **Random delays** before the later checks, the subject of the next section.
- **Keep the compiler from undoing it.** A compiler merges repeated identical checks and deletes a bounds check whose length it can prove, as it could for the constant 8 here. Hardened code reads the result through `volatile` accesses or compiler barriers, and the binary has to be inspected to confirm every check survived; [software countermeasures](/fault-countermeasures-in-software) shows how.

Figure 4 shows how the hardened routine below arranges these patterns. Execution starts at `entry`, and the `boot` instruction sits above it, where only the taken branch of check 3 can reach it.

![A flowchart of the hardened routine. Two length checks guard the header copy and lead to an alarm on failure. Check 1 compares the result word with 0x5A3C and leads to a plain refusal on failure. After a random delay, check 2 compares the complemented copy and leads to the alarm on failure. A flow-counter check leads to the alarm. After a second random delay, check 3 branches to boot only on equality; falling through leads to the alarm.](figures/hardened-flow.svg)

*Figure 4. The hardened routine. Green paths continue, the grey path is a plain refusal, red paths raise an alarm, and only one taken branch reaches boot.*

```python id="hardened-routine"
HARD = """
go:    boot                  # reached only by the taken branch of check 3
entry: li   a2, 8            # header copy: 8 bytes into a 16-byte buffer
       li   t1, 16
       bltu t1, a2, alarm    # length checked twice before the copy
       bltu t1, a2, alarm
       copy a2
       li   t0, 0x5A3C       # the one word that means valid
       li   s0, 0x100        # flow counter
       lw   a0, verify_ret
       bne  a0, t0, stop     # check 1: a plain refusal
       addi s0, s0, 0x15
       delay                 # random 0..9 cycles
       lw   a1, verify_inv   # check 2: the complement the verifier also wrote
       xori a1, a1, -1
       bne  a1, t0, alarm    # disagreeing with check 1 means an attack
       addi s0, s0, 0x2A
       li   t2, 0x13F        # 0x100 + 0x15 + 0x2A
       bne  s0, t2, alarm    # both steps ran
       delay
       lw   a0, verify_ret
       beq  a0, t0, go       # check 3: only a taken branch boots
alarm: trap
stop:  fail
"""
```

The program around this routine injects every set of one, two and three faults into the cycles of a good boot, with both delays at 0, and prints the outcomes and every three-fault set that boots or overflows.

```text output-of="hardened"
no fault: boot for a valid image, refuse for a bad one; window: 21 cycles
1 fault(s): {'crash': 1, 'detect': 5, 'refuse': 15}
2 fault(s): {'crash': 15, 'detect': 86, 'refuse': 109}
3 fault(s): {'boot': 1, 'crash': 109, 'detect': 694, 'overflow': 1, 'refuse': 525}
3 faults at cycles (0, 2, 3) -> overflow
3 faults at cycles (8, 13, 19) -> boot
```

<details><summary>Full program</summary>

```python title="hardened.py"
# Hardened boot code under 1, 2 and 3 faults (simulated on the toy machine in bootvm.py).
from itertools import combinations
from bootvm import run, campaign

HARD = """
go:    boot                  # reached only by the taken branch of check 3
entry: li   a2, 8            # header copy: 8 bytes into a 16-byte buffer
       li   t1, 16
       bltu t1, a2, alarm    # length checked twice before the copy
       bltu t1, a2, alarm
       copy a2
       li   t0, 0x5A3C       # the one word that means valid
       li   s0, 0x100        # flow counter
       lw   a0, verify_ret
       bne  a0, t0, stop     # check 1: a plain refusal
       addi s0, s0, 0x15
       delay                 # random 0..9 cycles
       lw   a1, verify_inv   # check 2: the complement the verifier also wrote
       xori a1, a1, -1
       bne  a1, t0, alarm    # disagreeing with check 1 means an attack
       addi s0, s0, 0x2A
       li   t2, 0x13F        # 0x100 + 0x15 + 0x2A
       bne  s0, t2, alarm    # both steps ran
       delay
       lw   a0, verify_ret
       beq  a0, t0, go       # check 3: only a taken branch boots
alarm: trap
stop:  fail
"""
START = {'a2': 0x208}                                    # the same leftover length
OK, NOK = 0x5A3C, 0xA5C3                                 # valid and invalid result words
GOOD = {'verify_ret': OK, 'verify_inv': ~OK & 0xFFFFFFFF}
BAD = {'verify_ret': NOK, 'verify_inv': ~NOK & 0xFFFFFFFF}

if __name__ == '__main__':
    n = len(run(HARD, GOOD, START)[1])                   # delays 0 here
    print('no fault:', run(HARD, GOOD, START)[0], 'for a valid image,',
          run(HARD, BAD, START)[0], 'for a bad one; window:', n, 'cycles')
    for k in (1, 2, 3):
        print(f'{k} fault(s):', dict(sorted(campaign(HARD, BAD, START, k, n).items())))
    for c in combinations(range(n), 3):
        if run(HARD, BAD, START, set(c))[0] in ('boot', 'overflow'):
            print('3 faults at cycles', c, '->', run(HARD, BAD, START, set(c))[0])
```

</details>

The repeated check and the hardened routine side by side, where a triple is a set of three faults:

| | Repeated check | Hardened |
|---|---|---|
| Fewest faults to boot | 3 | 3 |
| Fewest faults to overflow | 1 | 3 |
| Triples that boot or overflow | 25 of 84 | 2 of 1,330 |
| Triples detected | 0 of 84 | 694 of 1,330 |

Hardening did not push the decision above three faults, which the repeated check already needed. What changed is everything around the decision. The copy now needs three faults as well. Only 1 of the 1,330 three-fault sets boots, the one that inverts all three checks, and 694 of them, more than half, end in an alarm that the chip can count. An attacker who tries three-fault combinations without knowing the timing sets off an alarm in most attempts for every one that works.

Shared state is the weak point that remains. All three checks compare against the same register `t0`. With the encodings above, a skipped `li t0` leaves 0 there, which matches neither word, and check 1 refuses. Had the verifier used 0 for "invalid", that one skip would make all three checks pass at once, which is why redundant checks should not share a constant. The flow counter, for its part, adds little in this model: the only faults it catches are faults on its own instructions (the two `li` that set it up, the two `addi` and an inverted `bne s0, t2`), none of which would have done any harm. It earns its place against faults that change the program counter and jump over a check, which the model does not include.

<Quiz id="q7" />

## Random delays {#random-delays}

The multi-fault search relies on each target sitting at a fixed offset after the trigger. A random delay before each protected step, a few cycles of spinning whose length comes from a hardware random number generator, moves the targets on every boot. Saß and his co-authors propose this countermeasure, inserted by a compiler pass only before assignments marked as security-critical, so that the rest of the code is unaffected. They observed that missing a target by less than one clock cycle of the device already gave no successes, so short delays are enough. They estimate that with two targets, each preceded by a random delay of 0 to 9 cycles, two successful glitches become 100 times less likely.

The hardened routine has two `delay` instructions, before checks 2 and 3. The program below fixes the attacker's schedule, three glitches at chosen cycles, and runs it against all 100 equally likely pairs of delays.

```python title="delays.py"
# Random delays against a fixed fault schedule (simulated on the toy machine in bootvm.py).
from itertools import combinations, product
from bootvm import run
from hardened import HARD, START, GOOD, BAD

D = 10                                               # each delay is 0..9 cycles, equally likely
PAIRS = list(product(range(D), repeat=2))
n = len(run(HARD, GOOD, START, delays=(0, 0))[1])
wide = n + 2 * (D - 1)                               # every cycle a delayed run can reach


def boots(cycles):                                   # delay pairs for which a schedule boots
    return sum(run(HARD, BAD, START, set(cycles), d)[0] == 'boot' for d in PAIRS)


tuned = [c for c in combinations(range(n), 3) if run(HARD, BAD, START, set(c), (0, 0))[0] == 'boot']
print('schedule that boots when both delays are 0:', tuned)
print(f'that schedule boots for {boots(tuned[0])} of {len(PAIRS)} delay pairs')
best = max(combinations(range(wide), 3), key=boots)
print(f'best 3-fault schedule in {wide} cycles: {best}, boots for {boots(best)} of {len(PAIRS)}')
first = tuned[0][0]                                  # check 1 runs before any delay
best4 = max((c for c in combinations(range(wide), 4) if first in c), key=boots)
print(f'best 4-fault schedule: {best4}, boots for {boots(best4)} of {len(PAIRS)}')
print(f'cost: {2 * sum(range(D)) / D} extra cycles per boot on average, {2 * (D - 1)} at most')
```

```text output-of="delays"
schedule that boots when both delays are 0: [(8, 13, 19)]
that schedule boots for 1 of 100 delay pairs
best 3-fault schedule in 39 cycles: (8, 13, 19), boots for 1 of 100
best 4-fault schedule: (8, 10, 13, 19), boots for 10 of 100
cost: 9.0 extra cycles per boot on average, 18 at most
```

The schedule tuned for zero delays boots for 1 pair of delays in 100, and no other three-fault schedule over the 39 cycles a delayed run can reach does better. This is the factor of 100 the paper states. The second glitch lands only if the first delay has the one value it was tuned for, probability $\frac{1}{10}$, and the third only if the second delay does too, so the schedule succeeds with probability $\frac{1}{10} \times \frac{1}{10} = \frac{1}{100}$. The cost is small: 9 extra cycles per boot on average and 18 at most.

![Two 10 by 10 grids of delay pairs, first delay across from 0 to 9 and second delay down from 0 to 9. In the left grid, for the three-fault schedule, only the cell for delays 0 and 0 is red. In the right grid, for the four-fault schedule that also skips the first delay instruction, the whole row for second delay 0 is red, 10 cells.](figures/delay-grid.svg)

*Figure 5. Which delay pairs a fixed schedule defeats. A fourth glitch on the first delay instruction removes that delay's randomness.*

The fourth line of the output shows the weakness, drawn in Figure 5. A fourth glitch that skips the first `delay` instruction removes its randomness, and the schedule then boots for 10 pairs in 100, whenever the second delay is 0. Each delay costs the attacker either one more fault or a factor of ten in attempts, so the delay code needs the same protection as the checks. Two further limits apply.

- The delays must come from a random source that differs on every boot. A sequence that repeats after each reset is simply a different fixed timing, and the sweep finds it.
- An attacker who watches the chip's power consumption or electromagnetic emission can trigger on the check itself instead of on the start of boot. That removes the delays from the timing, and it is the standard answer to random delays in side-channel work as well.

<Quiz id="q8" />

## Evaluating a hardened boot path {#evaluation}

A hardened boot path is evaluated the way the toy routine was, at larger scale and on several levels.

- **Exhaustive fault simulation.** Every cycle of the boot path, under each fault model (skip, branch inversion, register corruption), for single faults and for pairs. The result is the order of the attack, the smallest number of faults that bypasses, for every decision and for every value used before verification. [The next chapter](/fault-simulation-emulation-and-formal-analysis) moves the same idea down to RTL and gates, where faults hit flip-flops instead of instructions.
- **Campaigns on the chip.** Glitch campaigns over offset and width, run by the vendor or an evaluation lab. A rate is a binomial proportion and needs a confidence interval, as [campaign statistics](/fault-campaign-statistics) explains; zero successes bounds the rate from above and does not prove resistance.
- **The number of faults assumed.** The μ-Glitch results show that an evaluation must state how many faults per boot it assumes and whether the attacker can trigger close to the target.
- **The response to detection.** How many detected anomalies the chip tolerates before it stops booting, and whether that count survives a power cycle, decides how many attempts an attacker gets. The 7,600 detected attempts per success computed above is the kind of number to compare with that budget.
- **Hardware support.** Software patterns cost cycles and code size and still fall to enough faults. Brown-out and glitch detectors, clock monitors, shadow registers and lockstep cores, treated in [hardware countermeasures](/fault-countermeasures-in-hardware), catch the injection itself. The published cases show why both are needed: the brown-out detector in the μ-Glitch work was evaded by splitting a glitch in two, and the ESP32 checks were evaded through data.

## Where the model breaks {#limits}

The toy machine treats each fault as a clean skip or a clean branch inversion in one cycle, and an attempt either hits or misses. Real glitches also corrupt register values, as in the published copy-length case, change one fetched instruction into another valid one, or disturb several instructions at once, and their success per attempt is far below 1. The model has no program-counter faults, which is why the flow counter showed no benefit. Its counts rank designs under one stated fault model, the same role an exhaustive campaign plays in a real evaluation, and the published rates are the reminder of how a real chip behaves.

A last exercise ties the detection count to a design decision. Take the four-target attack with the rates used above: a success in $3 \times 10^{-6}$ of attempts and a detected inconsistency in 0.0228 of attempts. A chip records each detection and refuses to boot for good at the 10th. What is the probability that the attacker succeeds before that happens?

> [!SOLUTION] Show solution
> 1. Ignore attempts that do nothing; only successes and detections matter. Each such event is a success with probability $q = \dfrac{3 \times 10^{-6}}{3 \times 10^{-6} + 0.0228} \approx 1.3 \times 10^{-4}$.
> 2. The attacker loses only if the first 10 events are all detections, which has probability $(1 - q)^{10} \approx 0.99869$.
> 3. The chance of success before the lockout is therefore $1 - (1 - q)^{10} \approx 0.0013$, about one chip in 760. Without the counter the same attacker succeeds about every 12 hours.

## Sources {#sources}

- Courk, "Fault Injection Attacks against the ESP32-C3 and ESP32-C6", blog post, January 2024.
- X. M. Saß, R. Mitev and A.-R. Sadeghi, "Oops..! I Glitched It Again! How to Multi-Glitch the Glitching-Protections on ARM TrustZone-M", USENIX Security Symposium, 2023.
- C. Bozzato, R. Focardi and F. Palmarini, "Shaping the Glitch: Optimizing Voltage Fault Injection Attacks", IACR Transactions on Cryptographic Hardware and Embedded Systems, 2019.
