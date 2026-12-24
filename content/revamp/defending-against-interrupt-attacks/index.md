---
title: "Defending Against Interrupt Attacks: Padding, Double Padding, Randomised Delays and Secure Interrupt Handling"
slug: "defending-against-interrupt-attacks"
date: "2026-12-24"
updated: "2026-12-24"
description: "An interruptible enclave leaks through the interrupt latency, the time it needs after it resumes and the number of interrupts it accepts. This chapter builds the defences on a toy core (padding at entry and on return, random delays, and interrupt handling that protects registers, the stack and the vector table) and shows how each is proved, broken and paid for."
tags: [hardware-security, interrupts, side-channels, nemesis, interrupt-padding, enclaves, trusted-execution, sancus]
series: "hardware-security"
series_order: 101
teaches: [hws-interrupt-padding, hws-double-padding, hws-randomised-interrupt-delay, hws-secure-interrupt-handling]
mentions: [hws-nemesis-mechanism, hws-single-stepping]
prerequisites: [single-stepping-enclaves-and-mcus]
merged_from: []
---

An enclave on a small microcontroller has to be interruptible. Peripherals report events through interrupts, a real-time system must answer them within a fixed bound, and an operating system can share the processor only if it can take the processor back. The [Nemesis attack](/interrupt-latency-side-channels) showed what this costs. An interrupt is taken only when the running instruction completes, so the time from the interrupt request to the first instruction of the handler tells the attacker how many cycles that instruction still needed. [Single-stepping](/single-stepping-enclaves-and-mcus) repeats the measurement after every instruction and turns it into a trace of the whole run.

This chapter is about the defences. The main one is padding: the hardware waits extra cycles so that every interrupt takes the same time. Busi and colleagues (IEEE Computer Security Foundations Symposium, 2020) showed that the padding must be applied twice, before the handler and on the return to the enclave, and proved that their design adds no leak to the Sancus enclave processor. Bognar, Van Bulck and Piessens (IEEE Symposium on Security and Privacy, 2022) then found where the implementation and the model behind the proof part ways. Random delays and the protection of registers, the stack and the vector table complete the picture. Every experiment runs on a small Python model of an in-order core with fixed instruction timings.

**Prerequisites:** [single-stepping](/single-stepping-enclaves-and-mcus) and the [Nemesis latency channel](/interrupt-latency-side-channels); the Sancus and openIPE designs from [microcontroller TEEs](/microcontroller-tees#sancus); [constant-time programming](/constant-time-programming).

## The attacker and what must be hidden {#threat-model}

The defences assume the attacker of the Nemesis and single-stepping chapters. It controls all software outside the enclave: the operating system, the interrupt handlers and a timer peripheral that counts cycles and can raise an interrupt in any cycle it chooses. It can run the enclave as often as it likes, on inputs it picks. It cannot read enclave memory and does not probe the chip physically. A peripheral with direct memory access (DMA) under the attacker's control comes up in the section on [counting](#counting).

With a cycle-accurate timer, the attacker can measure three quantities around each interrupt, and a defence must make all three independent of the enclave's secrets:

1. **The interrupt latency**: the cycles from the interrupt request to the first instruction of the attacker's handler.
2. **The resume-to-end time**: the cycles from the return into the enclave until the enclave finishes.
3. **The interrupt count**: how many interrupts the enclave accepts before it finishes, when the attacker raises a new one shortly after every return.

The start-to-end time of an uninterrupted call is the ordinary timing channel, which [constant-time code](/constant-time-programming) removes; the defences here protect enclaves whose start-to-end time is already balanced. Interrupts also have an architectural side, covered under [secure interrupt handling](#secure-handling): an interrupt hands control to code the attacker wrote, so the enclave's registers, the saved state and the table of handler addresses need protection as well.

Busi and colleagues state the goal precisely. Call two enclaves *equivalent* if no attacker program around them can tell them apart. Adding interrupts is secure when enclaves that are equivalent on the processor without interrupts are still equivalent with them, and the other way round. The first direction says that interrupts add no new attack; the second keeps the extended processor compatible with the old one. Together the two directions are called **full abstraction**, a notion borrowed from secure compilation.

<Quiz id="q1" />

## A balanced password check {#leaky-check}

The toy core behaves like the openMSP430, the open-source MSP430 core that Sancus extends: every instruction takes a fixed number of cycles between 1 and 6, and an interrupt is taken when the current instruction ends. The enclave below is the core of the example Busi and colleagues use, a password check in the style of the one Nemesis attacked; their listing first loads four addresses and the stored password with five 2-cycle `MOV`s that both paths share, which the model leaves out. It compares the input with the stored password and branches. On success it stores a value with a 4-cycle `MOV`; on failure it runs two 1-cycle `NOP`s and a 2-cycle `JMP`, which take the same 4 cycles.

| Enclave cycle | ok path | fail path |
|---|---|---|
| 0 | `CMP` (1 cycle) | `CMP` (1 cycle) |
| 1 to 2 | `JZ` (2 cycles) | `JZ` (2 cycles) |
| 3 to 6 | `MOV` (4 cycles) | `NOP`, `NOP`, `JMP` (1, 1, 2 cycles) |
| 7 | `SUB` (1 cycle) | `SUB` (1 cycle) |

The ok path takes $1 + 2 + 4 + 1 = 8$ cycles and the fail path $1 + 2 + 1 + 1 + 2 + 1 = 8$, so a timer read before and after the call sees 8 cycles either way. This is the classic way to balance a branch.

Suppose the attacker's timer raises the interrupt in cycle $t_1$ and the instruction running in that cycle ends in cycle $t_2$. The handler starts after the instruction has finished and after a fixed entry cost (saving the program counter and status, fetching the vector), which is the same for every interrupt. The part that varies is

$$
r = t_2 - t_1,
$$

the number of cycles the interrupted instruction still needed, which lies between 1 and that instruction's length. The model below drops the fixed entry cost and reports $r$ as the latency. `locate` finds the instruction running in cycle `a`; `observe` returns what the attacker measures under a `policy`, either `"none"` or a defence from the next two sections.

```python id="model-core"
def locate(blocks, a):
    """Index of the block running in cycle a and the cycles r = t2 - t1 it still needs."""
    start = 0
    for i, n in enumerate(blocks):
        if a < start + n:
            return i, start + n - a
        start += n
    return None, 0                       # the enclave has already finished


def observe(prog, a, policy):
    """One IRQ in enclave cycle a: (latency, resume-to-end) as the attacker measures them."""
    blocks = [n for _, n in prog]
    i, r = locate(blocks, a)
    rest = sum(blocks[i + 1:])           # cycles after the interrupted instruction
    p1 = T - r if policy in ("entry", "double") else 0
    p2 = r if policy == "double" else 0
    return r + p1, p2 + rest
```

A short driver raises one interrupt in each of the 8 cycles, on a fresh run each time, and prints the latency:

```text id="leak-out"
ok    latency by IRQ cycle 0-7: [1, 2, 1, 4, 3, 2, 1, 1]
fail  latency by IRQ cycle 0-7: [1, 2, 1, 1, 1, 2, 1, 1]
IRQ in cycle 3: 4 vs 1 cycles
```

<details><summary>Full program</summary>

```python title="irqmodel.py" id="model-full"
"""A toy enclave core for the chapter: instruction cycle counts, timer interrupts and padding.

Model assumptions: an interrupt raised in cycle t1 is taken when the running instruction (or padding block) ends,
in cycle t2; the fixed cost of entering the handler is the same every time and is left out; every cycle of an
instruction uses the memory bus and padding cycles leave it free. Nothing is random.
"""
T = 6                                    # padding target: the longest instruction takes 6 cycles

# The password check: both paths take 8 cycles from start to end.
OK = [("CMP", 1), ("JZ", 2), ("MOV", 4), ("SUB", 1)]
FAIL = [("CMP", 1), ("JZ", 2), ("NOP", 1), ("NOP", 1), ("JMP", 2), ("SUB", 1)]


def locate(blocks, a):
    """Index of the block running in cycle a and the cycles r = t2 - t1 it still needs."""
    start = 0
    for i, n in enumerate(blocks):
        if a < start + n:
            return i, start + n - a
        start += n
    return None, 0                       # the enclave has already finished


def observe(prog, a, policy):
    """One IRQ in enclave cycle a: (latency, resume-to-end) as the attacker measures them."""
    blocks = [n for _, n in prog]
    i, r = locate(blocks, a)
    rest = sum(blocks[i + 1:])           # cycles after the interrupted instruction
    p1 = T - r if policy in ("entry", "double") else 0
    p2 = r if policy == "double" else 0
    return r + p1, p2 + rest


def step(prog, policy, gap):
    """Single-stepping: each IRQ comes `gap` cycles after the previous resume. Returns the IRQ count."""
    blocks, count = [n for _, n in prog], 0
    while count < 100:
        i, r = locate(blocks, gap)
        if i is None:
            return count                 # the enclave finished before the next IRQ
        blocks = blocks[i + 1:]
        if policy == "double":
            blocks = [r] + blocks        # return padding: an interruptible block of r cycles
        count += 1
    return None                          # no progress: every IRQ lands before the enclave moves on


def bus_idle(prog, a, policy):
    """Cycles between the IRQ and the handler in which the core leaves the memory bus free."""
    latency, _ = observe(prog, a, policy)
    _, r = locate([n for _, n in prog], a)
    return latency - r                   # the padding cycles
```

```python title="leak.py" id="leak-full"
"""Nemesis on the toy core: the interrupt latency at every enclave cycle, with no defence."""
from irqmodel import OK, FAIL, observe

for name, prog in (("ok", OK), ("fail", FAIL)):
    lat = [observe(prog, a, "none")[0] for a in range(8)]
    print(f"{name:4}  latency by IRQ cycle 0-7: {lat}")
print("IRQ in cycle 3:", observe(OK, 3, "none")[0], "vs", observe(FAIL, 3, "none")[0], "cycles")
```

</details>

The two rows differ in one place. An interrupt raised in cycle 3, the first cycle after the branch, meets the 4-cycle `MOV` on the ok path and a 1-cycle `NOP` on the fail path, so the handler starts 4 or 1 cycles later, the 3-cycle difference Busi and colleagues point out for this program. One interrupt per run tells a correct password from a wrong one.

![Two horizontal strips of 8 cycles, numbered 0 to 8 along the top. The ok path is CMP in cycle 0, JZ in cycles 1 and 2, a 4-cycle MOV in cycles 3 to 6 and SUB in cycle 7. The fail path has the same CMP and JZ, then NOP, NOP and a 2-cycle JMP in cycles 3 to 6, then SUB. A dashed line marks an interrupt request at the start of cycle 3. Below the ok strip a bracket from cycle 3 to the end of the MOV is labelled latency 4; below the fail strip a bracket over the first NOP is labelled latency 1.](figures/nemesis-leak.svg)

*Figure 1. The leak the defences must close. Both paths take 8 cycles, but an interrupt in cycle 3 waits 4 cycles for the MOV and 1 cycle for the NOP.*

## Padding the entry to a constant {#entry-padding}

The obvious fix is to make the hardware wait. When an interrupt request arrives in cycle $t_1$ while the enclave runs, the core starts a counter. When the current instruction ends in cycle $t_2$, the core waits

$$
p_1 = T - (t_2 - t_1)
$$

more cycles before it jumps to the handler, so the handler always starts $T$ cycles after the request, plus the fixed entry cost. $T$ must be at least the length of the longest instruction: an interrupt in the first cycle of that instruction has $t_2 - t_1$ equal to its length, and a smaller $T$ would ask for a negative wait. With $T$ equal to the longest instruction, padding raises the average latency but leaves the worst case, which is what a real-time designer budgets, unchanged, since such an interrupt already waited that long.

On the toy core the longest instruction takes 6 cycles, the same bound as the openMSP430, so $T = 6$. Three interrupts show the rule:

- An interrupt in cycle 1 meets `JZ` with $r = 2$ cycles to go, so $p_1 = 6 - 2 = 4$.
- An interrupt in cycle 3 of the ok path meets the `MOV` with $r = 4$, so $p_1 = 6 - 4 = 2$.
- An interrupt in cycle 3 of the fail path meets a `NOP` with $r = 1$, so $p_1 = 6 - 1 = 5$.

In each case the handler starts 6 cycles after the request.

**Problem.** A core's instructions take between 1 and 5 cycles, and entering a handler costs a fixed 3 cycles. Choose the smallest safe $T$. An interrupt arrives in the second cycle of a 5-cycle instruction. How many padding cycles are added, and how long after the request does the handler start?

> [!SOLUTION] Show solution
>
> 1. The longest instruction takes 5 cycles, so the smallest safe target is $T = 5$.
> 2. An interrupt in the second cycle of a 5-cycle instruction leaves $r = 5 - 1 = 4$ cycles to finish it.
> 3. The padding is
>
>    $$
>    p_1 = T - r = 5 - 4 = 1.
>    $$
>
> 4. The handler starts $r + p_1 + 3 = 4 + 1 + 3 = 8$ cycles after the request, the value every other interrupt sees as well.

The program below applies the model's `"entry"` policy, which adds $p_1$, and then the double padding of the next section. It raises an interrupt in every cycle and prints both quantities the attacker measures, then the largest difference between the paths:

```python title="padding.py"
"""Entry padding alone and double padding: what the attacker still sees."""
from irqmodel import OK, FAIL, T, observe

for policy in ("entry", "double"):
    print(f"policy {policy}, T = {T}")
    for name, prog in (("ok", OK), ("fail", FAIL)):
        seen = [observe(prog, a, policy) for a in range(8)]
        print(f"  {name:4} (latency, resume-to-end): {seen}")
    diff = max(abs(x - y) for a in range(8)
               for x, y in zip(observe(OK, a, policy), observe(FAIL, a, policy)))
    print(f"  largest difference between the paths: {diff} cycles")
```

```text id="padding-out"
policy entry, T = 6
  ok   (latency, resume-to-end): [(6, 7), (6, 5), (6, 5), (6, 1), (6, 1), (6, 1), (6, 1), (6, 0)]
  fail (latency, resume-to-end): [(6, 7), (6, 5), (6, 5), (6, 4), (6, 3), (6, 1), (6, 1), (6, 0)]
  largest difference between the paths: 3 cycles
policy double, T = 6
  ok   (latency, resume-to-end): [(6, 8), (6, 7), (6, 6), (6, 5), (6, 4), (6, 3), (6, 2), (6, 1)]
  fail (latency, resume-to-end): [(6, 8), (6, 7), (6, 6), (6, 5), (6, 4), (6, 3), (6, 2), (6, 1)]
  largest difference between the paths: 0 cycles
```

With entry padding alone, every latency is 6, but the second number of each pair still differs in cycles 3 and 4, and the largest difference between the paths is still 3 cycles.

<Quiz id="q2" />

## Padding the return as well {#double-padding}

The second number is the resume-to-end time. Busi and colleagues describe the attack. The attacker raises an interrupt in cycle 3, sees the constant latency of 6, lets its handler return, and times how long the enclave needs to finish. On the ok path the 4-cycle `MOV` completed inside the padded window, so only the 1-cycle `SUB` is left. On the fail path only the first `NOP` completed, so `NOP`, `JMP` and `SUB` are left, $1 + 2 + 1 = 4$ cycles. The cycles the interrupted instruction used are hidden in the window before the handler, and the rest of the run is shorter by exactly those cycles. Entry padding moved the leak from the latency to the remaining time.

The fix is a second pad. When the handler executes the return-from-interrupt instruction (`reti` on the MSP430), the core waits

$$
p_2 = t_2 - t_1
$$

cycles before it runs the next enclave instruction. The two pads add up to $p_1 + p_2 = T$, and the hidden cycles are put back on the enclave's side of the return. The scheme is called **double padding**.

**Why it works.** Let the enclave need $C$ cycles when nobody interrupts it, and let the interrupt arrive in enclave cycle $a$. The interrupted instruction ends $r$ cycles later, at enclave cycle $a + r$, so $C - a - r$ cycles of enclave code remain after it. With the return pad, the resume-to-end time is

$$
p_2 + (C - a - r) = r + C - a - r = C - a.
$$

The result depends only on $C$, which the balanced branch makes equal on both paths, and on $a$, which the attacker chose. For the toy enclave $C = 8$, and an interrupt in cycle 3 leaves $8 - 3 = 5$ cycles on both paths: $4 + 1$ on the ok path (the pad and `SUB`) and $1 + 4$ on the fail path (the pad and the three instructions). The `"double"` rows of the output above show the latency 6 and the resume-to-end time $8 - a$ in every cycle on both paths, and a largest difference of 0 cycles.

Busi and colleagues summarise the property: the attacker may raise an interrupt in any cycle $a$, the handler always starts $T$ cycles later, and after the return the enclave needs exactly the time it would still have needed from cycle $a$. In their hardware design, called SancusV, the variable part of the cost is at most $T$ padding cycles at the interrupt and at most $T$ at the return.

![A timeline in two rows with T = 6. Top row, on the interrupt: CMP in cycle 0, the interrupt request at the start of cycle 1, JZ running for r = 2 cycles, then 4 padding cycles labelled p1 = T − r, then the attacker's handler. A brace from the request to the handler is labelled latency T = 6. Bottom row, on the return: after reti, 2 padding cycles labelled p2 = r, then the 4-cycle MOV and SUB of the ok path. A brace over the return padding and the two instructions is labelled resume-to-end 2 + 5 = 7.](figures/double-padding.svg)

*Figure 2. Double padding for an interrupt in cycle 1 on the ok path. The 2 cycles JZ needed are paid back after reti, so the remaining time is 7, as if the enclave had never been stopped.*

The return padding is itself interruptible. The hardware treats the $p_2$ cycles like one instruction of $p_2$ cycles, so an interrupt that arrives during them is padded like any other. The [next section](#counting) shows why.

> [!DEEPER] Going deeper
>
> SancusV keeps three counters. The first starts at zero when an interrupt request arrives and counts up until the interrupted instruction finishes, so it ends at $t_2 - t_1$, the pad the next `reti` will need. The second is loaded with $T$ minus that value and counts down the entry pad while the core waits. The third is loaded from the first when a `reti` returns into the enclave and counts down the return pad. Two counters are needed for the return because an interrupt that arrives during the return padding must start a new measurement for the following `reti` while the current one is still counting. The return pad is applied even when the interrupted instruction was a jump out of the enclave, since otherwise the attacker could work out the entry pad from when its own code next runs.

<Quiz id="q3" />

<Quiz id="q4" />

## Counting interrupts, and a DMA observer {#counting}

Van Bulck and colleagues pointed out a third channel in the Nemesis paper (ACM CCS 2018). On a core whose interrupt latency is constant, the attacker can still count how many times the enclave can be interrupted before it finishes. Interrupts are taken at instruction boundaries, so if the attacker raises the next interrupt in the first cycle after every return, each interrupt ends one instruction, and the count is the number of instructions on the path. The ok path has 4 instructions and the fail path 6, although both take 8 cycles. The Nemesis authors concluded that constant-time interrupt logic is necessary but not sufficient.

The model's `step` function plays this attack. It keeps the enclave's remaining work as a list of blocks, raises an interrupt `gap` cycles after each return and counts interrupts until the enclave finishes; under double padding, the return pad goes back on the front of the list as an interruptible block:

```python id="model-step"
def step(prog, policy, gap):
    """Single-stepping: each IRQ comes `gap` cycles after the previous resume. Returns the IRQ count."""
    blocks, count = [n for _, n in prog], 0
    while count < 100:
        i, r = locate(blocks, gap)
        if i is None:
            return count                 # the enclave finished before the next IRQ
        blocks = blocks[i + 1:]
        if policy == "double":
            blocks = [r] + blocks        # return padding: an interruptible block of r cycles
        count += 1
    return None                          # no progress: every IRQ lands before the enclave moves on
```

A driver runs it for both paths under entry padding with a gap of 0 cycles and under double padding with gaps of 0 and 1 cycle. Its last line belongs to the DMA observer described below:

```text id="counting-out"
entry  gap 0: interrupts ok 4, fail 6
double gap 0: interrupts ok no progress, fail no progress
double gap 1: interrupts ok 7, fail 7
idle bus cycles, IRQ in cycle 3: ok 2 fail 5
```

<details><summary>Full program</summary>

```python title="counting.py" id="counting-full"
"""What padding must also handle: counting interrupts, and a DMA observer counting idle bus cycles."""
from irqmodel import OK, FAIL, step, bus_idle

for policy, gap in (("entry", 0), ("double", 0), ("double", 1)):
    counts = [step(prog, policy, gap) for prog in (OK, FAIL)]
    shown = ["no progress" if c is None else c for c in counts]
    print(f"{policy:6} gap {gap}: interrupts ok {shown[0]}, fail {shown[1]}")
print("idle bus cycles, IRQ in cycle 3: ok", bus_idle(OK, 3, "double"),
      "fail", bus_idle(FAIL, 3, "double"))
```

</details>

With entry padding only, the count is 4 against 6. Double padding closes the channel because the return pad is interruptible. An interrupt in the first cycle after a return lands in the return pad; the core finishes the pad inside the padded window and returns with the same pad again, so the enclave makes no progress and the attacker only zero-steps. An attacker who waits one cycle instead advances the enclave by exactly one cycle per interrupt, whatever instruction is running, and counts 7 interrupts on both paths. Busi and colleagues list this attack among those their design must stop.

![Four strips of 8 cycles each. Entry padding only, ok path: interrupt marks at cycles 0, 1, 3 and 7, one at the start of each instruction, 4 interrupts. Entry padding only, fail path: marks at 0, 1, 3, 4, 5 and 7, 6 interrupts. Double padding, ok path and fail path: marks at every cycle from 1 to 7, 7 interrupts each, with the instruction boundaries drawn faintly.](figures/counting.svg)

*Figure 3. Counting interrupts. With constant latency alone, each interrupt ends one instruction and the count reveals the path. With interruptible return padding, each interrupt advances the enclave by one cycle on either path.*

**A DMA observer.** Bognar, Van Bulck and Piessens found a channel that padding opens by itself. SancusV was built on an older openMSP430 without DMA, but newer openMSP430 versions and upstream Sancus support it, and there the processor and DMA devices share the memory bus: a DMA request waits while the processor uses it. The paper's example enclave balances both its timing and its memory accesses: on both paths the processor fetches from program memory in every cycle. Padding cycles, however, use no memory. A DMA peripheral that issues a request in every cycle sees which requests are served at once, counts the free cycles between the interrupt and the handler, and so learns $p_1 = T - r$, which gives back $r$. In the model, where every instruction cycle uses the bus, an interrupt in cycle 3 leaves 2 idle cycles on the ok path and 5 on the fail path. The authors suggest turning DMA off while an enclave runs (care is needed, since even DMA requests still in flight can leak); making the padding cycles issue the same bus traffic as real instructions is the other option. The [bus contention chapter](/bus-contention-and-dma-timing-channels) treats DMA observers in general.

<Quiz id="q5" />

## Randomised delays {#random-delay}

Padding needs a core whose instruction times are fixed and known. A second family of defences adds a random delay to every interrupt instead, so that the latency no longer pins down the instruction.

Take the leaky core again, without padding, and add a delay $D$ drawn uniformly from 0 to $R - 1$ cycles, fresh for each interrupt. For an interrupt in cycle 3 the attacker now sees $4 + D$ on the ok path and $1 + D$ on the fail path. With $R = 16$, the ok path gives latencies from 4 to 19 and the fail path from 1 to 16. A latency between 4 and 16 could come from either path and says nothing. A latency of 1, 2 or 3 can only come from the fail path, and 17, 18 or 19 only from the ok path. With a gap of $\Delta$ cycles between the two raw latencies ($\Delta = 3$ here), one run decides the secret with probability

$$
P_1 = \frac{\Delta}{R} = \frac{3}{16} = 0.1875,
$$

and $n$ independent runs decide it with probability

$$
P_n = 1 - \left(1 - \frac{\Delta}{R}\right)^{n}.
$$

For $n = 20$ runs this is $1 - (13/16)^{20} = 0.984$. The program below checks both numbers by simulation, with a fixed seed:

```python title="random_delay.py"
"""A random interrupt delay of 0..R-1 cycles on top of the raw latency: noise, not removal."""
import random
from irqmodel import OK, FAIL, observe

R, SEED, A = 16, 2026, 3                 # delay range, seed, IRQ cycle (first cycle after JZ)
rng = random.Random(SEED)
base = {"ok": observe(OK, A, "none")[0], "fail": observe(FAIL, A, "none")[0]}
lo, hi = base["fail"] + R - 1, base["ok"]          # outside [hi, lo] a single run decides
samples = {s: [b + rng.randrange(R) for _ in range(100000)] for s, b in base.items()}
for s, xs in samples.items():
    decisive = sum(x < hi or x > lo for x in xs) / len(xs)
    print(f"{s:4}: latency {min(xs)}..{max(xs)}, mean {sum(xs) / len(xs):.2f}, "
          f"one run decides {decisive:.4f}")
wins = 0
for _ in range(10000):                   # attacker: 20 runs, look for one outside the overlap
    xs = [base["ok"] + rng.randrange(R) for _ in range(20)]
    wins += any(x > lo for x in xs)
print(f"seed {SEED}: after 20 runs the secret is known in {wins / 10000:.4f} of trials")
```

```text id="random-out"
ok  : latency 4..19, mean 11.50, one run decides 0.1878
fail: latency 1..16, mean 8.49, one run decides 0.1889
seed 2026: after 20 runs the secret is known in 0.9829 of trials
```

The simulated rates of 0.1878 and 0.1889 match $3/16$, and 0.9829 matches 0.984 within the sampling error of 10,000 trials. The means differ by about 3 cycles, so an attacker who simply averages also recovers the gap. A random delay turns a deterministic one-shot leak into a statistical one: it multiplies the runs the attacker needs (on average $R/\Delta = 16/3$, about 5, until the first decisive run) but cannot stop an attacker who may repeat the victim without limit. It also leaves the other two channels open: the resume-to-end times stay 1 and 4 cycles, and the count stays 4 against 6.

![Two rows of 16 equal bars on a latency axis from 0 to 20 cycles. The fail path covers latencies 1 to 16 and the ok path 4 to 19. The overlap from 4 to 16 is boxed with a dashed outline and marked "either path". The fail bars at 1 to 3 and the ok bars at 17 to 19 are highlighted and marked "decides", and a note gives the probability that one run decides as 3/16.](figures/random-delay.svg)

*Figure 4. A uniform delay of 0 to 15 cycles on top of the raw latencies 4 and 1. Only the three values at each end identify the path, so one run decides with probability 3/16.*

Published designs use randomisation mainly against stepping, where the attacker needs many precisely placed interrupts within one run. ChaosINTC, by Zhu and colleagues (ACM/IEEE Design Automation Conference, 2023), delays the delivery of each interrupt by a variable time to prevent the frequent interrupts that stepping relies on, and pairs this with protection of the interrupt handlers, which are isolated and checked for integrity; the authors evaluated it on an open-source RISC-V core on an FPGA and report marginal hardware and performance cost. The M-Step authors (Rodrigues, Bognar, Pinto and Van Bulck, USENIX Security 2026) prototyped a software version for TrustZone-M that adds a pseudo-random delay of fewer than 10 cycles to each interrupt; they observed that the latency became much less correlated with the interrupted instruction and present the prototype as an initial sanity check, leaving a full implementation to future work.

**Detecting excessive interrupts** is a way to bound the number of interrupts: an enclave that learns it was interrupted can count the interrupts and destroy its secrets above a threshold. The Nemesis authors explain why this is weak on its own: benign interrupts are common, and a single well-placed interrupt already leaks the password branch. Detection works better as a limit on closely spaced interrupts, one of the jobs the M-Step authors give to the trampoline of the next section.

On a small core with exact timings, double padding removes the latency channel completely, while a random delay only blurs it.

<Quiz id="q6" />

## Secure interrupt handling {#secure-handling}

An interrupt also transfers control, in the middle of enclave code, to a handler the attacker may have written. In the openIPE paper (IEEE EuroS&P 2025), Bognar and Van Bulck list three ways an interrupt hurts an isolated region: an untrusted handler can read or corrupt registers that were not cleared, the latency leaks (Nemesis), and a stack pointer set by the attacker can make the hardware save the interrupted state into the wrong place. A secure design answers each and also decides who owns the table of handler addresses.

**Registers.** On interrupt, the enclave's registers must be saved and then cleared before the untrusted handler runs, and restored on the return. Where they are saved matters. Busi and colleagues found during their proof that saving the state in memory the enclave itself can access is not secure: two enclaves that watch the save area and behave differently when it changes could be told apart, which breaks the equivalence the proof demands. SancusV therefore saves the state in a hardware backup register file. The restore must also happen exactly once: Bognar and colleagues found that the implementation's return instruction did not clear the flag marking the backup as full, so an attacker could make later returns load the enclave's registers again.

**The stack pointer.** The MSP430 pushes the program counter and the status register onto the stack when it takes an interrupt. If untrusted code points the stack pointer into protected memory, calls the protected code and interrupts it, the hardware itself writes into the region; if the stack pointer instead points to unprotected memory, the pushed program counter and status register of the protected code become visible to the attacker. A secure design switches to a trusted stack in hardware or refuses such a push.

**The vector table and the handler.** Whoever controls the table of handler addresses controls where every interrupt goes. In openIPE's firmware-based scheme, FW-IRQ, every interrupt first enters a small trusted firmware dispatcher, which keeps a split vector table: the enclave and the untrusted code each register handlers in their own memory, and the firmware records which side owns each interrupt source. The dispatcher decides whether a switch between the two sides is needed, saves and clears the registers, and pads the latency using the timer value to compute how long the interrupted instruction ran. It writes the number of return-padding cycles into enclave memory, and the enclave's entry code pads by that amount after the return. The prototype pads only interrupts from the main timer and needs a timer period of at least 7 cycles, longer than the longest instruction. A malicious enclave must not touch interrupt control either: Bognar and colleagues found that SancusV enclaves could change the global interrupt-enable bit, the vector table and the timer, so an enclave that disables interrupts one instruction earlier than an otherwise identical enclave could be told apart from it.

![A vertical flow. The enclave runs; an interrupt request goes to a trusted dispatcher (firmware or secure world) with three steps: pad the latency to T, save and clear the registers, note the return pad. The dispatcher calls the untrusted handler. The handler returns with reti to the trusted side, which restores the registers and pads p2 cycles before the enclave resumes. A side note says the vector table is held by trusted code.](figures/secure-dispatch.svg)

*Figure 5. Secure interrupt handling with a trusted dispatcher, as in openIPE's FW-IRQ and the TrustZone-M trampoline. The untrusted handler only ever sees a padded, cleaned state.*

On Arm Cortex-M with [TrustZone-M](/trustzone-m#banked) there is no software monitor, and an interrupt for the non-secure world switches directly to its handler, bypassing the secure firmware. The M-Step authors propose a trampoline: when the secure world is entered, it points the non-secure vector table register (VTOR) at a table of its own in non-secure-callable memory, so every non-secure interrupt first enters secure code, which can clear state, pad or randomise the latency and limit bursts of interrupts before it branches to the real handler; the original VTOR is restored when the secure world exits.

**Disabling interrupts** is the simplest answer: an enclave that cannot be interrupted cannot be timed per instruction. In software, as Texas Instruments recommends for its IPE regions, it costs 8 bytes and 6 cycles on openIPE but is error-prone, because an interrupt can arrive between the entry into the region and the instruction that disables interrupts. In hardware, as in the original Sancus design, it is free. Either way the enclave loses interrupt-driven peripherals, the system loses secure scheduling and low-latency interrupts, and a malicious enclave can keep the processor forever; the M-Step authors call it unsuitable for safety-critical real-time systems. The opposite problem exists too: on openIPE, untrusted code can disable interrupts, so a handler that never returns starves the enclave.

> [!DEEPER] Going deeper
>
> On Intel SGX the defence moved into the enclave. AEX-Notify, by Constable and colleagues (USENIX Security 2023), lets an enclave register a trusted handler that runs after every asynchronous exit, the exit caused by an interrupt or exception. The handler uses a constant-time disassembler to find the memory the next enclave instruction will touch and prefetches it before that instruction runs. The attacker's precise stepping relies on making the first instruction after the resume slow, which gives its timer a wide window to land in; with the working set prefetched, that instruction runs quickly and the timer can no longer reliably stop the enclave after exactly one instruction. It makes stepping imprecise and does not hide the interrupt latency itself. Intel added the extension to a revision of the SGX specification.

<Quiz id="q7" />

## How the defences are evaluated {#evaluation}

Interrupt defences are judged by proofs over a model, by simulation and by attack research on the implementation, with SancusV as the case study for all three.

**The proof.** Busi and colleagues wrote a cycle-level formal semantics of Sancus with and without interrupts, in which every instruction has its documented cycle count and the longest takes 6 cycles, and proved full abstraction by hand. The proof covers what the model contains: one enclave, one timer that can interrupt in any cycle, and an attacker that controls all other software.

**The gap.** Bognar, Van Bulck and Piessens audited the SancusV implementation against that model. They found no error in the proof's reasoning, but seven assumptions about the implementation that were false and two attacker capabilities that the model left out, and each of the nine leads to an attack on SancusV or on a port of it to newer hardware:

- On the real openMSP430, a non-jump instruction that follows a `reti` takes one extra cycle, and so does interrupt handling that follows a `reti`. With two carefully timed interrupts, the attacker's second handler starts in cycle 23 or 24 depending on which instruction the first interrupt hit, a complete bypass.
- The implementation lets an enclave write to program memory, and such a write takes 7 cycles, beyond the assumed bound of 6. Sancus's cryptographic instructions take thousands of cycles. The hardware counts the padding in a 3-bit counter that starts at 6, and a longer instruction makes it underflow, which breaks the padding.
- The padding is triggered by a signal raised for interrupts from the main timer, but the watchdog timer can also raise cycle-accurate interrupts, and those get no padding at all.
- A DMA observer, possible once SancusV runs on a DMA-capable openMSP430, counts the padding cycles (see the [counting section](#counting)).
- The `reti` flaw and the enclave's control over interrupts described under [secure interrupt handling](#secure-handling).

Their fixes follow the list: derive $T$ from the hardware description (for example by static analysis of the Verilog), abort and restart long instructions on interrupt or forbid them in enclaves, trigger padding on any interrupt source, and turn off DMA during enclave execution.

**Simulation.** A design can be checked the way the model checks itself: raise the interrupt in every cycle of a program, on every path, and compare what the attacker measures. The padding program does this for the toy core and finds a largest difference of 0 cycles under double padding; the [next chapter's lab](/lab-interrupt-latency-on-picorv32#sawtooth) does it for a small RISC-V core in RTL simulation.

**Cost.** The published numbers, all for openMSP430-based designs on FPGAs:

| Design | What it protects | Reported cost |
|---|---|---|
| SancusV, hardware double padding | latency, resume-to-end time, count; registers in a hardware backup | Sancus 2.0 baseline 1,239 slice registers and 2,712 LUTs; with state saving 1,488 and 2,849; with padding 1,499 and 2,854 |
| openIPE FW-IRQ, firmware padding | latency and resume-to-end time for timer interrupts; registers | 674 bytes of software (vector tables, stubs and firmware dispatcher); worst-case latency 417 cycles against 6 for an unprotected switch |
| openIPE SW-IRQ | registers only | 282 bytes of software; worst-case latency 198 cycles; 15 extra LUTs |
| Disabling interrupts in software | all three timing channels and registers once the disable instruction has run; an interrupt arriving before it is unprotected | 8 bytes and 6 cycles |

The SancusV numbers show where the area goes: saving the state accounts for 249 of the 260 extra registers, and the padding counters add 11 registers and 5 LUTs. FW-IRQ is slow but deterministic, and its authors point out that a hard real-time system can budget a fixed 417 cycles, whereas it cannot budget a latency that depends on secrets.

<Quiz id="q8" />

## Where the model stops {#limits}

Everything above relied on a core whose instructions take a fixed, documented number of cycles. On a processor with caches, branch predictors and out-of-order execution, the time an interrupted instruction needs depends on microarchitectural state; the Nemesis authors showed that interrupt latency on SGX reveals high-latency instructions and cache misses. There is no tight bound $T$ there, and Busi and colleagues say that their proof does not carry over, although they expect double padding to raise the bar as a heuristic. Randomised delays, interrupt-aware enclaves and limits on interrupt rates are built for that setting.

**Exercise.** A designer adds a 9-cycle multiply instruction to the toy core but keeps $T = 6$, and makes the hardware clamp a negative entry pad to 0. What latency does the attacker see when an interrupt arrives in the first cycle of the multiply, and what should the designer change?

> [!SOLUTION] Show solution
>
> 1. An interrupt in the first cycle of the multiply leaves $r = 9$ cycles.
> 2. The entry pad would be $6 - 9 = -3$, which the hardware clamps to 0, so the handler starts $9 + 0 = 9$ cycles after the request.
> 3. An interrupt in the second or third cycle of the multiply leaves $r = 8$ or $7$ and sees that many cycles; every interrupt that meets 6 or fewer remaining cycles sees 6. A latency above 6 therefore tells the attacker that a multiply was running, and its value tells in which cycle of the multiply the interrupt landed, which is the Nemesis leak again for that instruction.
> 4. The fix is to raise the target to the new longest instruction, $T = 9$. Every interrupt then waits 9 cycles, and the padding can add up to 9 cycles at entry and on return. An instruction too long to pad cheaply (a cryptographic instruction of thousands of cycles) is better aborted and restarted on interrupt, or kept out of enclaves.

The [lab chapter](/lab-interrupt-latency-on-picorv32) builds this measurement in RTL simulation: it raises the interrupt at every cycle offset on a small RISC-V core, shows the [latency pattern of multi-cycle instructions](/lab-interrupt-latency-on-picorv32#sawtooth) and a [branch balanced by instruction count that still leaks](/lab-interrupt-latency-on-picorv32#balanced-branch), and [adds padding](/lab-interrupt-latency-on-picorv32#padding) to watch the leak disappear.

## Sources {#sources}

- Busi et al., "Provably Secure Isolation for Interruptible Enclaved Execution on Small Microprocessors", CSF 2020.
- Bognar, Van Bulck and Piessens, "Mind the Gap: Studying the Insecurity of Provably Secure Embedded Trusted Execution Architectures", IEEE S&P 2022.
- Van Bulck, Piessens and Strackx, "Nemesis", ACM CCS 2018.
- Bognar and Van Bulck, "openIPE: An Extensible Memory Isolation Framework for Microcontrollers", IEEE EuroS&P 2025.
- Zhu et al., "ChaosINTC", DAC 2023.
- Rodrigues et al., "M-Step", USENIX Security 2026.
- Constable et al., "AEX-Notify", USENIX Security 2023.
