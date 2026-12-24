---
title: "Single-Stepping: Interrupting Every Instruction (SGX-Step, M-Step) and What It Enables"
slug: "single-stepping-enclaves-and-mcus"
date: "2026-12-24"
updated: "2026-12-24"
description: "An attacker who controls the timer can stop an enclave after every single instruction and take a measurement each time. This chapter shows how SGX-Step does it on Intel SGX and M-Step on TrustZone-M microcontrollers, what zero-steps and instruction counts reveal, and which defences make the steps imprecise."
tags: [hardware-security, side-channels, single-stepping, sgx-step, m-step, zero-stepping, enclaves, trustzone-m, interrupts]
series: "hardware-security"
series_order: 100
teaches: [hws-single-stepping, hws-zero-stepping, hws-instruction-counting-leak]
mentions: [hws-interrupt-latency-definition, hws-controlled-channel-attack]
prerequisites: [interrupt-latency-side-channels]
merged_from: []
---

The [interrupt latency channel](/interrupt-latency-side-channels) gives the attacker one measurement per interrupt: [the cycles the interrupted instruction still needed](/interrupt-latency-side-channels#definition). One measurement is rarely enough. The attacker wants a measurement after every instruction of the victim, so that it can line up the whole run and read off which path each branch took. This is single-stepping: the attacker interrupts the protected code after exactly one instruction, measures, lets exactly one more instruction run, and repeats until the victim finishes.

Hardware debuggers single-step programs all the time, but trusted execution environments switch that support off for protected code. This chapter shows how an attacker who controls the timer rebuilds it anyway. Van Bulck, Piessens and Strackx did this for Intel SGX enclaves with SGX-Step (SysTEX workshop, 2017). Rodrigues, Bognar, Pinto and Van Bulck did it for Arm TrustZone-M microcontrollers with M-Step (USENIX Security 2026), where the instructions behave less uniformly and the usual tools for checking progress are missing. Along the way we meet zero-steps, which the attacker first has to filter out and later learns to use, and the instruction-counting leak, which needs no timing difference at all. All experiments run on small Python models of a core.

**Prerequisites:** the [interrupt latency channel](/interrupt-latency-side-channels), the [SGX enclave model](/intel-sgx-enclaves-and-measurement#entry-exit-aex) with its asynchronous exits, the [controlled-channel attack](/attacks-on-enclaves-controlled-channels#controlled-channel), and [TrustZone-M](/trustzone-m) for the second half.

## The attacker and the stepping loop {#stepping-loop}

The attacker is the privileged software around the protected code. On SGX this is the operating system, which runs the enclave, owns its page tables and programs the timer of the local APIC, the interrupt controller next to each core. On a TrustZone-M microcontroller it is the Non-secure world, which owns timer peripherals and can interrupt the Secure world at any moment. The attacker cannot read the protected memory or registers, but it can start the victim as often as it likes on inputs it chooses. Sometimes it gets only one run, for example when the victim generates a key once.

The architectural single-step features are closed to this attacker. In enclave mode an x86 processor ignores the trap flag that normally raises a debug exception after each instruction, as well as hardware breakpoints and performance counters, unless the enclave was built in debug mode. What remains is the ordinary timer interrupt. An interrupt is taken at an instruction boundary, so a timer that fires while the first instruction after a resume is running stops the victim after exactly that instruction.

SGX-Step turns this into a loop, drawn in Figure 1:

1. The timer interrupt arrives while an enclave instruction runs.
2. The processor performs an asynchronous enclave exit (AEX): it saves the enclave's registers inside the enclave, loads synthetic values into the registers and enters the kernel's interrupt handler.
3. The kernel returns to the untrusted runtime code at the asynchronous exit pointer, in user space.
4. The attacker's code there takes its measurement: the latency, the page-table bits, the cache state.
5. It arms the timer again and executes `ERESUME`, which re-enters the enclave where it stopped.

![A loop of five boxes joined by arrows. Inside the enclave, one instruction runs. A timer interrupt leads to the AEX, which saves the registers inside the enclave and loads synthetic ones; the kernel handler returns to user space; the attacker measures latency, page bits or cache state; it arms the timer and executes ERESUME, which leads back to the first box. A dashed line separates the enclave from the untrusted side.](figures/step-loop.svg)

*Figure 1. The stepping loop. Each pass lets one enclave instruction run and gives the attacker one measurement.*

The hard part is step 5. The timer must fire after `ERESUME` has finished but before the second enclave instruction starts. Earlier attacks programmed the timer from the kernel and then crossed back to user space before resuming, and the varying length of that path made the arrival time jitter. Hähnel, Cui and Peinado (USENIX ATC 2017) interrupted about every three instructions, and only in a simulator; the branch shadowing attack of Lee and colleagues (USENIX Security 2017) reached about one interrupt per 50 instructions, or about 5 with the caches switched off. SGX-Step maps the APIC's timer registers into the attacker's user-space process, so arming the timer is a single store just before `ERESUME` and very little code runs in between. The timer runs in one-shot mode. Its counter ticks at the bus frequency of 100 MHz, which on the authors' two machines, with cores at 2.5 GHz and 3.4 GHz, is 25 and 34 times slower than the core clock.

<Quiz id="q1" />

## Hitting exactly one instruction {#one-instruction}

Each interrupt ends in one of three ways, depending on when it arrives.

> [!DEFINITION] Zero-step, single-step, multi-step
> A **zero-step** is an interrupt after which no victim instruction has completed; on SGX this means it arrived too early, during the resume. A **single-step** is an interrupt after which exactly one victim instruction has completed. A **multi-step** is an interrupt after which two or more have completed: it arrived too late, and the attacker lost the measurements between them.

A zero-step costs time and nothing else, since the next resume simply tries again. A multi-step is worse: the measurement for the skipped instruction is gone for that run. An attacker who must choose between the two therefore aims early.

How much room does it have? The interrupt yields a single-step exactly when it arrives during the first victim instruction after the resume. The window is as wide as that instruction is long. For a one-cycle instruction it is one cycle wide, much narrower than the jitter of any timer. Constable and colleagues (USENIX Security 2023) found why SGX-Step still works. SGX flushes the enclave's address translations on every entry, so the first instruction after `ERESUME` needs a page-table walk. Before arming the timer, SGX-Step clears the accessed bit in the page-directory (PMD) entry above the enclave's code page. The walk then has to set the bit, which takes a slow microcode assist, and the first instruction is stretched by several hundred cycles. They measured an assisted walk at a mean of 666 cycles against 27 cycles for an ordinary walk, on a timer whose arrival time had a standard deviation of 73 cycles.

The toy model below shrinks these numbers to friendly ones. The resume takes 10 cycles. The first victim instruction takes 6 cycles when the accessed-bit trick stretches it, and 1 cycle otherwise; the victim is a slide of one-cycle `NOP` instructions. The interrupt arrives at the programmed interval plus a jitter of up to 2 cycles either way.

```python id="step-core"
def step_once(interval, first, rng):
    """One resume: the number of victim instructions that complete before the interrupt is taken."""
    t = interval + rng.randint(-JITTER, JITTER) - RESUME   # arrival, counted from the end of the resume
    if t <= 0:
        return 0                     # pending when the resume ends: taken before any instruction
    if t <= first:
        return 1                     # arrives during the first instruction: taken when it ends
    return 1 + (t - first)           # every later 1-cycle NOP that has started also completes
```

A driver steps through a slide of 1000 `NOP`s with four settings and counts the outcomes:

```text id="step-out"
slow first instruction, interval 13: zero 0, single 1000, multi 0, interrupts 1000
slow first instruction, interval 12: zero 227, single 1000, multi 0, interrupts 1227
fast first instruction, interval 11: zero 276, single 170, multi 327, interrupts 773
fast first instruction, interval 9: zero 4309, single 1000, multi 0, interrupts 5309
```

<details><summary>Full program</summary>

```python title="stepping.py" id="step-full"
"""Toy single-stepping model: a fixed-length resume, then a slide of 1-cycle NOPs, one timer interrupt per resume.

Model assumptions: the resume takes RESUME cycles and cannot be interrupted; the first victim instruction after a
resume takes `first` cycles (long when a page walk has to set an accessed bit, 1 when its page is already cached);
every later NOP takes 1 cycle; the interrupt is taken at the end of the instruction during which it arrives; its
arrival cycle is the programmed interval plus a jitter drawn uniformly from -JITTER to +JITTER. Seeded: 2026.
"""
import random

RESUME = 10          # cycles of the resume before the first victim instruction starts
SLIDE = 1000         # victim instructions in the NOP slide
JITTER = 2           # the interrupt arrives up to 2 cycles early or late


def step_once(interval, first, rng):
    """One resume: the number of victim instructions that complete before the interrupt is taken."""
    t = interval + rng.randint(-JITTER, JITTER) - RESUME   # arrival, counted from the end of the resume
    if t <= 0:
        return 0                     # pending when the resume ends: taken before any instruction
    if t <= first:
        return 1                     # arrives during the first instruction: taken when it ends
    return 1 + (t - first)           # every later 1-cycle NOP that has started also completes


def run(interval, first, seed=2026):
    rng = random.Random(seed)
    done, count = 0, {"zero": 0, "single": 0, "multi": 0}
    while done < SLIDE:
        n = min(step_once(interval, first, rng), SLIDE - done)
        count["zero" if n == 0 else "single" if n == 1 else "multi"] += 1
        done += n
    return count


for label, first, interval in (("slow first instruction", 6, 13), ("slow first instruction", 6, 12),
                               ("fast first instruction", 1, 11), ("fast first instruction", 1, 9)):
    c = run(interval, first)
    print(f"{label}, interval {interval}: zero {c['zero']}, single {c['single']}, "
          f"multi {c['multi']}, interrupts {sum(c.values())}")
```

</details>

With the stretched first instruction, an interval of 13 makes the interrupt arrive 1 to 5 cycles into the 6-cycle window, so every interrupt is a single-step. An interval of 12 lets it arrive between 0 and 4 cycles after the resume ends; the arrival at 0 is a zero-step, which happens on one resume in 5, so about one zero-step for every 4 single-steps. With a one-cycle first instruction no interval works cleanly. An interval of 11 mixes all three outcomes, and the multi-steps lose instructions for good. An interval of 9 avoids multi-steps, but only one resume in 5 lands in the window, so the attacker pays about 4 zero-steps for every useful step. Figure 2 shows the window.

![Two timelines. Top: a resume of 10 cycles, then a first instruction stretched to 6 cycles, then one-cycle NOPs. Interrupt arrivals spread over 5 cycles all fall inside the first instruction: every interrupt is a single-step. Bottom: the same resume followed by a one-cycle first instruction. The 5-cycle spread of arrivals covers the end of the resume (zero-steps), the single cycle of the first instruction (single-step) and the following NOPs (multi-steps).](figures/step-window.svg)

*Figure 2. The single-step window is the length of the first instruction after the resume. Stretching it with a page walk makes the window wider than the timer jitter.*

The SGX-Step authors measured this on a slide of 100,000 `NOP`s. Their laptop saw 102,083 interrupts: exactly 100,000 single-steps, 2,083 zero-steps and no multi-steps, so 2.04% of the interrupts were zero-steps; their desktop saw 101,617 interrupts with 1,617 zero-steps, or 1.59%. Constable and colleagues later computed that a timer with their measured jitter lands inside a 500-cycle window around its mean 99.94% of the time, which matches these counts.

Two practical points complete the method. The right interval depends on the processor and its clock, so the SGX-Step authors found it by experiment, using a debug enclave whose interrupted instruction pointer the attacker may read; the same interval then works on production enclaves on that machine. And the attacker must recognise zero-steps in production, where it cannot read the instruction pointer. The accessed bit helps again: the processor sets it only if at least one enclave instruction ran after the resume, so a bit that is still clear after the interrupt marks a zero-step. One store to a page-directory entry thus widens the window and also tells the attacker whether the step happened.

<Quiz id="q2" />

## Zero-stepping as a tool {#zero-stepping}

So far zero-steps were waste to be filtered out. An attacker can also cause them on purpose and keep the victim at one point of its execution for as long as it likes. This is **zero-stepping**. A page fault does the same job: if the attacker unmaps the page that an instruction needs, the instruction faults, the attacker restores the page, and the instruction runs again.

Repeating one point is useful because many measurements are noisy and a single run gives each instruction only one chance. Skarlatos and colleagues showed with MicroScope (ISCA 2019) that an out-of-order core runs a few instructions after the faulting one before the fault is handled. These transient instructions never commit, so the attacker can replay them as often as it wants and collect many cache or port-contention samples from one architectural run of the victim. Lipp and colleagues used zero-stepping in PLATYPUS (IEEE Symposium on Security and Privacy, 2021) to read a slow software power counter many times for the same enclave instruction; the [software-visible power channels](/software-visible-power-channels#platypus) chapter tells that attack.

Zero-stepping and single-stepping need the same control over the timer and differ only in where the interrupt is aimed: before the first instruction completes, or just after. A defence against one therefore usually has to deal with the other, as the AEX-Notify design below does.

<Quiz id="q3" />

## Counting instructions to read a branch {#counting}

The simplest thing a stepping attacker can record is how many steps the victim makes, which is the number of instructions it executed. This **instruction-counting leak** reveals a branch whenever the two paths have different numbers of instructions, even if they take exactly the same time.

The toy victim below processes a 4-bit key. For each bit it calls a squaring routine on code page B, then tests the bit on code page A and runs one of two paths. The path for a 1 bit is a 3-cycle `MUL` and a 1-cycle `ADD`; the path for a 0 bit is four 1-cycle `NOP`s. Both take 4 cycles, so every call takes the same time whatever the key. The attacker steps the victim and records, per step, which code page the instruction came from, as a page-fault or accessed-bit observer can.

```python id="count-core"
def run(key, paths):
    """The single-step trace of one call: a list of (page, latency) pairs, one per instruction."""
    trace = []
    for bit in key:
        trace += [("B", n) for _, n in SQUARE]
        trace += [("A", n) for _, n in HEAD + paths[bit]]
    return trace


def visits(trace):
    """Split the trace into runs on the same page: [(page, [latencies]), ...]."""
    out = []
    for page, n in trace:
        if out and out[-1][0] == page:
            out[-1][1].append(n)
        else:
            out.append((page, [n]))
    return out
```

For the key 1010 the program prints:

```text id="count-out"
counts differ: pages BABABABA, steps per visit to A [4, 6, 4, 6]
  latencies on A, bit 1: [1, 2, 3, 1], bit 0: [1, 2, 1, 1, 1, 1]
counts equal: pages BABABABA, steps per visit to A [4, 4, 4, 4]
  latencies on A, bit 1: [1, 2, 3, 1], bit 0: [1, 2, 1, 3]
cycles per call over all 16 keys: [52]; keys read from counts: 16 of 16
```

<details><summary>Full program</summary>

```python title="counting.py" id="count-full"
"""Instruction counting on a toy enclave: a key-bit loop whose two paths take the same time.

Each key bit calls a square routine on code page B, then tests the bit on code page A and runs one of two paths.
Model assumptions: instructions have fixed cycle counts; the attacker single-steps every instruction and sees, per
step, the code page it came from (page-fault or accessed-bit channel) and the interrupt latency, which here equals
the cycle count of the stepped instruction (the interrupt arrives in its first cycle). Nothing is random.
"""
SQUARE = [("MUL", 3), ("ADD", 1), ("RET", 2)]          # page B, every bit
HEAD = [("AND", 1), ("BEQ", 2)]                        # page A: test the bit
PATHS = {  # page A: bit 1 and bit 0 take 4 cycles each
    "counts differ": {1: [("MUL", 3), ("ADD", 1)], 0: [("NOP", 1)] * 4},
    "counts equal": {1: [("MUL", 3), ("ADD", 1)], 0: [("ADD", 1), ("MUL", 3)]},
}


def run(key, paths):
    """The single-step trace of one call: a list of (page, latency) pairs, one per instruction."""
    trace = []
    for bit in key:
        trace += [("B", n) for _, n in SQUARE]
        trace += [("A", n) for _, n in HEAD + paths[bit]]
    return trace


def visits(trace):
    """Split the trace into runs on the same page: [(page, [latencies]), ...]."""
    out = []
    for page, n in trace:
        if out and out[-1][0] == page:
            out[-1][1].append(n)
        else:
            out.append((page, [n]))
    return out


key = [1, 0, 1, 0]
for name, paths in PATHS.items():
    runs = visits(run(key, paths))
    counts = [len(lat) for page, lat in runs if page == "A"]
    print(f"{name}: pages {''.join(p for p, _ in runs)}, steps per visit to A {counts}")
    print(f"  latencies on A, bit 1: {runs[1][1]}, bit 0: {runs[3][1]}")
keys = [[(k >> i) & 1 for i in (3, 2, 1, 0)] for k in range(16)]
cycles = {sum(n for _, n in run(k, PATHS["counts differ"])) for k in keys}


def read_key(k):
    """The attacker's guess: 4 steps on page A means bit 1, anything else bit 0."""
    runs = visits(run(k, PATHS["counts differ"]))
    return [1 if len(lat) == 4 else 0 for page, lat in runs if page == "A"]


print(f"cycles per call over all 16 keys: {sorted(cycles)}; keys read from counts: "
      f"{sum(read_key(k) == k for k in keys)} of 16")
```

</details>

Look first at the line "counts differ". The page sequence BABABABA is the same for every key: a pure page-level observer sees the victim alternate between the two pages four times and learns nothing. Counting the steps on page A during each visit gives 4, 6, 4, 6. The bit test takes 2 instructions, so a visit of 4 steps means the 2-instruction path of a 1 bit and a visit of 6 means the 4-instruction path of a 0 bit, and the key is 1010. The last line confirms that every call takes 52 cycles for all 16 keys, so a stopwatch around the call sees nothing, and that the counts recover all 16 keys.

![Bar chart of steps on page A for each of the four visits with key 1010: 4, 6, 4, 6. Under each bar the bit it reveals: 1, 0, 1, 0. A second row of bars shows the cycles of each visit on page A: 7, 7, 7, 7.](figures/counts.svg)

*Figure 3. The same 7 cycles per visit, but a different number of instructions. Counting steps reads the key; timing the visits does not.*

The SGX-Step authors gave a real example of this leak. A string-length loop compiled for size has 4 instructions per character, all on one code page, and reads the string from one data page, so page faults cannot show how long the string is. The authors single-stepped the loop on the 11-character string "SysTEX 2017" in 10,000 calls and recognised the length correctly in all of them, from the accessed bit of the string's page after each step; the number of steps alone gives the same answer. Van Bulck and colleagues later [pointed out](/interrupt-latency-side-channels#defences) in the Nemesis paper (ACM CCS 2018) that counting interrupts needs no latency difference, so making interrupt logic constant-time is necessary but not sufficient.

<Quiz id="q4" />

## Combining stepping with other channels {#combining}

Counting fails when both paths have the same number of instructions. The line "counts equal" in the program output shows such a victim: the 0 path is now a 1-cycle `ADD` followed by a 3-cycle `MUL`, so both paths have 2 instructions and 4 cycles, and every visit to page A has 4 steps. But the attacker takes a measurement at every step, and the interrupt latency of each step is the remaining time of that instruction (the wait $w$ of [the latency definition](/interrupt-latency-side-channels#definition), with the constant entry cost $H$ left out). With the interrupt arriving in the first cycle of each instruction, the latencies on page A read 1, 2, 3, 1 for a 1 bit and 1, 2, 1, 3 for a 0 bit. The order of the slow and the fast instruction gives the path away.

![Two rows of step marks on page A. Bit 1: four steps with latencies 1, 2, 3, 1 cycles, drawn as bars of those heights. Bit 0: four steps with latencies 1, 2, 1, 3. The first two steps, the bit test, are identical; steps 3 and 4 differ.](figures/latency-trace.svg)

*Figure 4. Equal instruction counts, different latency traces. Single-stepping gives the Nemesis channel one sample per instruction.*

This is the general pattern. Single-stepping leaks nothing by itself; it decides when the attacker looks, and makes every other channel as fine as one instruction:

- **Latency.** One [Nemesis](/interrupt-latency-side-channels#boundary) sample per instruction, as in Figure 4. On SGX the latencies are noisy, so attacks repeat the victim and [take medians](/interrupt-latency-side-channels#sgx).
- **Pages.** The [controlled channel](/attacks-on-enclaves-controlled-channels#controlled-channel) sees 4 KiB pages. Moghimi, Van Bulck, Heninger, Piessens and Sunar showed in CopyCat (USENIX Security 2020) that counting the instructions executed on each page, as in our toy, reconstructs control flow at the granularity of single instructions. They extracted complete keys from widely used cryptographic libraries in a single run of the victim.
- **Caches and predictors.** A [Prime+Probe](/cache-attack-classes) measurement after every instruction shows which cache sets that one instruction touched.

Compiler defences that rely on instructions running too close together to separate fail against this. [Zigzagger](/interrupt-latency-side-channels#sgx), a defence against branch shadowing, replaces a secret branch by a conditional move and a short trampoline of unconditional jumps that ends in one indirect jump, on the assumption that the jumps run almost simultaneously. The SGX-Step authors stepped a 21-instruction Zigzagger snippet 10,000 times, saw every jump of the trampoline separately and never had a multi-step.

<Quiz id="q5" />

## M-Step: stepping a microcontroller {#m-step}

On a microcontroller the picture changes in three ways, which Rodrigues and colleagues worked through for TrustZone-M. Their threat model is the standard one for [TrustZone-M](/trustzone-m#banked): the attacker controls the whole Non-secure world, including the timer peripherals, and calls a service in the Secure world; the Secure software has no memory-safety bugs but may contain subtle secret-dependent control flow. On a cross-world interrupt the hardware saves the Secure registers on the Secure stack and clears them, so the attacker cannot read them. This defeats earlier microcontroller steppers, which read protected code out of the registers an interrupt left behind.

**No page tables.** A Cortex-M core has no virtual memory, so there is no accessed bit to stretch the first instruction or to detect zero-steps. M-Step uses the interrupt latency itself. A timer peripheral counts cycles; the attacker's handler starts it just before returning into the Secure world and stops it on entry to the next handler, so the count, minus the programmed interval, is the latency.

**Three kinds of instructions.** In the [Cortex-M exception model](/cortex-m-exceptions-and-mpu), some instructions can be interrupted part-way. Interrupting a Cortex-M33 at every cycle of single instructions and watching whether the program counter advances, the authors sorted instructions into three classes, shown in Figure 5:

- **Atomic** instructions, such as `MOV`, `ADD`, and single loads and stores `LDR` and `STR`, finish before the interrupt is taken, exactly like the instructions of the toy core above and of the [Ibex table](/interrupt-latency-side-channels#classes).
- **Resumable** instructions, such as `PUSH` and `POP` of several registers, stop after the transfer under way and continue where they left off. On resumption they need one extra, undocumented cycle to restore their state.
- **Restartable** instructions, such as the double-word `LDRD` and `STRD` and, contrary to Arm's documentation, multiplies and divides, are abandoned when an interrupt arrives before their last cycle and start again from the beginning afterwards.

![Three rows. Atomic: a 2-cycle instruction, an interrupt in its first cycle, the instruction finishes and then the handler runs. Resumable: a 4-transfer PUSH interrupted after its first transfer; after the handler, one extra restore cycle and the three remaining transfers. Restartable: a 4-cycle UDIV interrupted in cycle 2; its two cycles are discarded and after the handler it runs all 4 cycles again.](figures/cortex-m-classes.svg)

*Figure 5. The three interrupt behaviours of Cortex-M instructions. Only an interrupt in the last cycle lets a restartable instruction finish.*

This adds a fourth outcome to the three of SGX. A **partial-step** is an interrupt inside a resumable instruction after which some of its transfers are done but the program counter has not moved. Restartable instructions are harder still: an interrupt aimed at the first cycle of the next instruction lands in a non-final cycle of a restartable one and makes no progress, however often it is repeated. Such a stuck interrupt, like one that lands in the restore cycle of a resumed instruction, completes no instruction, so it also counts as a zero-step.

**Uneven memory.** Even atomic loads differ. On the authors' board, a load from the first SRAM bank delayed the interrupt by 1 cycle, a load from the second bank by 3 and one from flash by 2, with the stack in the first bank. Which memory an instruction touched is therefore visible in its latency.

M-Step handles all of this with a conservative rule. It starts with the shortest interval that single-steps an atomic instruction and keeps it as long as the victim makes progress. An interrupt before any Secure instruction runs shows the fixed context-switch latency $L_0$; one that meets a restartable instruction, or the restore cycle of a resumed one, shows a slightly larger latency $L_1$. A run of $N$ identical latencies in a row, where $N$ is the **streak limit**, means the victim is stuck, and only then does M-Step add one cycle to the interval. It is designed never to skip an instruction, and pays with many zero-steps; the published results below show where that design falls short. The toy below applies the same rule to six Cortex-M-like instructions: in our model a switch into the Secure world takes 2 cycles, a zero-step during the switch shows $L_0 = 5$, a stuck interrupt shows $L_1 = 6$, and progress shows 7 or more.

```python id="mstep-core"
def single_step(code, streak_limit=None, fixed=None):
    """Step through `code`. The attacker sees only the latency: L0 or L1 means no progress. With a streak limit it
    adds a cycle to the interval after that many such latencies in a row, and goes back to BASE on progress."""
    i, left, clk, zeros = 0, None, fixed or BASE, 0
    count, seen = {"zero": 0, "partial": 0, "single": 0, "multi": 0}, []
    while i < len(code) and sum(count.values()) < 1000:
        done, after, lat = interrupt(code, i, left, clk)
        if done == 0:
            kind = "zero" if after == left else "partial"
        else:
            kind = "single" if done == 1 and after is None else "multi"
        count[kind] += 1
        seen.append(lat)
        i, left = i + done, after
        if fixed is None:
            stuck = lat <= L1
            zeros = zeros + 1 if stuck else 0
            if not stuck:
                clk = BASE
            elif zeros == streak_limit:
                clk, zeros = clk + 1, 0
    return count, i, seen
```

The victim is `MOV`, `LDR`, a 4-register `PUSH`, a 4-cycle `UDIV`, `ADD` and a 3-cycle `LDRD`:

```text id="mstep-out"
streak limit 2: zero 16, partial 3, single 6, multi 0, interrupts 25, all 6 instructions
streak limit 4: zero 32, partial 3, single 6, multi 0, interrupts 41, all 6 instructions
fixed interval 6: zero 0, partial 1, single 2, multi 2, interrupts 5, all 6 instructions
fixed interval 3: zero 997, partial 1, single 2, multi 0, interrupts 1000, stuck at PUSH
latencies seen with streak limit 2: 7 8 7 6 6 7 6 6 7 6 6 7 6 6 6 6 6 6 7 7 6 6 6 6 7
```

<details><summary>Full program</summary>

```python title="mstep.py" id="mstep-full"
"""A toy Cortex-M core with three interrupt behaviours, single-stepped by a simplified M-Step timer rule.

Model assumptions: re-entering the secure world takes SWITCH cycles; the timer interrupt arrives `clk` cycles after
the re-entry starts, with no jitter. Atomic instructions finish before the interrupt is taken. A restartable
instruction is abandoned when the interrupt arrives before its last cycle. A resumable instruction is a list of
1-cycle transfers: the transfer under way finishes and the rest wait; on resume it first spends one restore cycle.
Latencies: 5 when the interrupt arrives during the switch (L0), 6 when it meets an abandoned instruction or a restore
cycle (L1), 6 + w when the running instruction or transfer still needs w cycles. Nothing is random.
"""
SWITCH, L0, L1, BASE = 2, 5, 6, 3      # BASE: the interval that lands in the first cycle of an instruction
CODE = [("MOV", "atomic", 1), ("LDR", "atomic", 2), ("PUSH", "resumable", 4),
        ("UDIV", "restartable", 4), ("ADD", "atomic", 1), ("LDRD", "restartable", 3)]


def interrupt(code, i, left, clk):
    """Run from re-entry until the interrupt is taken: (instructions completed, transfers left, latency).

    `left` counts the transfers a partly done resumable instruction still has to make, else it is None."""
    t, done = SWITCH, 0
    if clk <= SWITCH:
        return 0, left, L0
    for name, kind, n in code[i:]:
        if kind == "resumable":
            todo = n if left is None else left
            if todo < n:                               # resumed: one restore cycle first
                t += 1
                if clk == t:
                    return done, left, L1
            if clk <= t + todo:                        # the transfer under way finishes, the rest wait
                return (done + 1, None, L1 + 1) if todo == 1 else (done, todo - 1, L1 + 1)
            t += todo
        elif clk <= t + n:
            if kind == "restartable" and clk < t + n:
                return done, None, L1                  # abandoned: it starts again after the handler
            return done + 1, None, L1 + t + n - clk + 1
        else:
            t += n
        done, left = done + 1, None
    return done, None, None


def single_step(code, streak_limit=None, fixed=None):
    """Step through `code`. The attacker sees only the latency: L0 or L1 means no progress. With a streak limit it
    adds a cycle to the interval after that many such latencies in a row, and goes back to BASE on progress."""
    i, left, clk, zeros = 0, None, fixed or BASE, 0
    count, seen = {"zero": 0, "partial": 0, "single": 0, "multi": 0}, []
    while i < len(code) and sum(count.values()) < 1000:
        done, after, lat = interrupt(code, i, left, clk)
        if done == 0:
            kind = "zero" if after == left else "partial"
        else:
            kind = "single" if done == 1 and after is None else "multi"
        count[kind] += 1
        seen.append(lat)
        i, left = i + done, after
        if fixed is None:
            stuck = lat <= L1
            zeros = zeros + 1 if stuck else 0
            if not stuck:
                clk = BASE
            elif zeros == streak_limit:
                clk, zeros = clk + 1, 0
    return count, i, seen


for label, kw in (("streak limit 2", {"streak_limit": 2}), ("streak limit 4", {"streak_limit": 4}),
                  ("fixed interval 6", {"fixed": 6}), ("fixed interval 3", {"fixed": 3})):
    c, reached, seen = single_step(CODE, **kw)
    end = "all 6 instructions" if reached == len(CODE) else f"stuck at {CODE[reached][0]}"
    print(f"{label}: zero {c['zero']}, partial {c['partial']}, single {c['single']}, "
          f"multi {c['multi']}, interrupts {sum(c.values())}, {end}")
print("latencies seen with streak limit 2:", " ".join(map(str, single_step(CODE, streak_limit=2)[2])))
```

</details>

With a streak limit of 2, the attacker steps all six instructions without a single multi-step. `MOV` and `LDR` take one interrupt each, with latencies 7 and 8 that reveal their lengths. The `PUSH` takes a partial step, and every later transfer first hits the restore cycle twice (latency 6) before the extra cycle lets it through. The `UDIV` needs three extra cycles before the interrupt lands in its last one, at a cost of 6 zero-steps. In total 25 interrupts give 9 steps, and doubling the streak limit to 4 doubles the zero-steps to 32. A fixed interval long enough for the `UDIV` is cheap, 5 interrupts in all, but two of them are multi-steps that lose instructions, and a fixed interval tuned for atomic instructions never gets past the resumed `PUSH`. In this toy the latencies $L_0$ and $L_1$ never coincide with a real step, so even $N = 1$ would be safe; on real hardware a genuine step can show the same latency as a stuck one, and a streak of identical values is the evidence M-Step relies on.

**The published results.** The authors ran M-Step on a Cortex-M33 at 110 MHz under Trusted Firmware-M, Arm's reference Secure-world software, attacking its default cryptographic library, Mbed TLS. On a synthetic stream of 2,000 resumable instructions M-Step needed 33,667 interrupts, of which 29,337 were zero-steps and 2,334 partial-steps. A full RSA decryption took 8.74 million interrupts for 1.99 million steps, about 4.4 interrupts per step, with only 7 multi-steps, or 0.8 per million interrupts, and ten runs gave identical traces. The method's stated weakness is long runs of consecutive restartable instructions: a synthetic stream of them produced 146 multi-steps in 3,868 interrupts, about 38,000 per million.

The attack itself targets the binary extended Euclidean algorithm, which Mbed TLS used to compute modular inverses. Its sequence of right shifts and conditional subtractions depends on the secret inputs, and since the final state is known, replaying the operations backwards from it recovers the inputs. The authors profiled the latency pattern of each code path once, then matched those templates against a single trace. During RSA key generation, a call leaked the secret primes $P$ and $Q$, and with them the private key, from one run; they repeated the attack on 10 different keys and succeeded every time. Arm assigned CVE-2025-54764, and a fixed Mbed TLS release replaced the algorithm with a constant-time one. The same experiments measured, through the interrupt latency, the operand-dependent time of individual integer divisions, and so refuted the [earlier claim](/interrupt-latency-side-channels#boundary) that Cortex-M cores, with their interruptible instructions, are immune to interrupt-latency attacks.

<Quiz id="q6" />

## Beyond SGX and Cortex-M {#other-tees}

The same idea has been carried to most trusted execution environments in which untrusted software controls the timer. The M-Step paper's survey lists SEV-Step for AMD SEV-SNP [confidential VMs](/confidential-vms-amd-sev) (2023), and TDX-Step (2023), TDXdown (2024) and TDXploit (2025) for Intel TDX [trust domains](/confidential-vms-tdx-cca-cove). Steppers for TrustZone on application processors, CacheGrab (2019) and Load-Step (2021), interrupt every few instructions rather than after exactly one. An unpublished Sancus-Step (2019) targets the openMSP430. SGX-Step itself has been used in more than 48 academic publications.

RISC-V enclaves such as [Keystone](/riscv-enclaves-keystone-and-penglai) put a security monitor in machine mode, and the monitor decides what happens to an interrupt that arrives while an enclave runs. If it hands the interrupt to an untrusted operating system that also programs the [machine timer](/riscv-timers-clint-and-sstc), the stepping loop works there too, since RISC-V cores also take interrupts at instruction boundaries; the monitor is then the natural place for the defences of the next section.

## Defences and what they cost {#defences}

**Constant-time code** removes what stepping would reveal: if the instruction sequence, the memory addresses and the operand-dependent latencies do not depend on secrets, a perfect trace of every instruction shows nothing. This is the only complete defence, but it is hard to achieve: the M-Step authors found subtle secret-dependent control flow in a vetted library, and compilers can insert variable-time instructions, such as divisions, into code that is constant-time at the source level.

**Detecting frequent interrupts.** A stepped enclave is interrupted after every instruction, a rate no benign system produces. T-SGX (Shih, Lee, Kim and Peinado, NDSS 2017) runs enclave code inside hardware transactions, which abort on every interrupt or fault, and stops the program after more than 10 aborts in a row; its average overhead was 50%. Déjà Vu (Chen and colleagues, AsiaCCS 2017) keeps a reference clock inside the enclave to notice the slowdown. The SGX-Step authors noted three limits: the transactional memory both designs need is missing on many SGX processors, including their laptop; the overhead is significant; and a threshold is a heuristic, since benign interrupts and cache conflicts under load also slow an enclave down. Intel's TDX module likewise detects high interrupt rates and adds random delays, and researchers found flaws in that mechanism that needed further patches.

**AEX-Notify** (Constable, Van Bulck and colleagues, USENIX Security 2023) removes the root cause found earlier in this chapter. It is an extension of the SGX instruction set, now in Intel's specification, that lets an enclave register a trusted handler to run after every asynchronous exit, before the interrupted code resumes. The handler decodes the next instruction with a constant-time disassembler and prefetches everything it will touch, then jumps to it; an interrupt during this last phase restarts the handler from the beginning, so the prefetch and the jump behave as one atomic step. The first instruction after the resume is then fast, as in the "fast first instruction" lines of our toy, and since the handler itself touches the code page, the accessed bit no longer tells the attacker whether the victim made progress. The highest single-step success rate the authors could reach against it was about 4%, and 22% with targeted cache contention. An attack needs many consecutive steps, and with no way to tell which runs were stepped correctly, ten steps in a row succeed with probability $0.22^{10} = 2.66 \times 10^{-7}$, or about once in 3.8 million attempts. The cost falls on interrupts only: resuming the enclave slows from 6,500 to 10,300 cycles, 58% more, which with one benign interrupt per million cycles is under 0.4% overall.

**On microcontrollers** the M-Step authors weighed two simple options and one design. Disabling Non-secure interrupts while Secure code runs stops the attack but breaks the fixed, low interrupt latency that real-time systems need, and [bus contention](/bus-contention-and-dma-timing-channels#shared-state) still leaks from such a victim. Routing all peripherals and their interrupts through the Secure world enlarges the Secure software. Their proposal is a sanitising trampoline: on entry to the Secure world, the Secure firmware points the Non-secure vector table at its own entry points, so every Non-secure interrupt passes through Secure code that can pad or randomise the latency, prefetch, or limit how closely interrupts follow each other, before it jumps to the real handler. Their prototype added a pseudo-random delay of fewer than 10 cycles per interrupt, and they report only that the latency trace became much less informative; a full design and its evaluation are future work. Padding the latency to a constant, at entry and on return, is the subject of the [next chapter](/defending-against-interrupt-attacks).

<Quiz id="q7" />

## A last exercise {#last-exercise}

An enclave runs a loop whose body has two paths. Path X has 5 instructions and takes 9 cycles; path Y has 3 instructions and takes 9 cycles. The loop runs 8 times on the bits of a secret byte, choosing X for a 1 bit. An attacker who single-steps the whole loop counts 32 steps in the loop bodies. How many 1 bits does the byte have, and what could the attacker do to learn their positions?

> [!SOLUTION] Show solution
>
> 1. Let $x$ be the number of 1 bits. The step count is $5x + 3(8 - x) = 24 + 2x$.
> 2. Setting $24 + 2x = 32$ gives $x = 4$: the byte has four 1 bits, although every run takes $8 \times 9 = 72$ cycles.
> 3. To find the positions, the attacker needs to know where each iteration begins. A fixed instruction at the loop head, recognised by its page (in CopyCat's style) or by its latency, splits the trace into 8 segments; a segment of 5 steps is a 1 bit and one of 3 steps a 0 bit.
> 4. The fix is to make both paths execute the same instructions, for example by computing both results and selecting one with a constant-time conditional move.

## Sources {#sources}

- Van Bulck, Piessens and Strackx, "SGX-Step: A Practical Attack Framework for Precise Enclave Execution Control", SysTEX 2017.
- Rodrigues, Bognar, Pinto and Van Bulck, "M-Step: A Single-Stepping Framework for Side-Channel Analysis on TrustZone-M", USENIX Security 2026.
- Constable et al., "AEX-Notify: Thwarting Precise Single-Stepping Attacks through Interrupt Awareness for Intel SGX Enclaves", USENIX Security 2023.
- Van Bulck, Piessens and Strackx, "Nemesis: Studying Microarchitectural Timing Leaks in Rudimentary CPU Interrupt Logic", ACM CCS 2018.
- Moghimi, Van Bulck, Heninger, Piessens and Sunar, "CopyCat: Controlled Instruction-Level Attacks on Enclaves", USENIX Security 2020.
- Skarlatos et al., "MicroScope: Enabling Microarchitectural Replay Attacks", ISCA 2019.
- Lipp et al., "PLATYPUS: Software-based Power Side-Channel Attacks on x86", IEEE S&P 2021.
- Shih, Lee, Kim and Peinado, "T-SGX: Eradicating Controlled-Channel Attacks Against Enclave Programs", NDSS 2017.
- Chen, Zhang, Reiter and Zhang, "Detecting Privileged Side-Channel Attacks in Shielded Execution with Déjà Vu", AsiaCCS 2017.
