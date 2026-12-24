---
title: "Interrupt Latency as a Side Channel: Nemesis and the Instruction-Granular Leak"
slug: "interrupt-latency-side-channels"
date: "2026-12-24"
updated: "2026-12-24"
description: "A processor takes an interrupt only after the running instruction completes, so the time until the handler starts tells an attacker which instruction was running. This chapter defines interrupt latency, works out the latency of each instruction class on a small RISC-V core, and follows the Nemesis attack on Sancus and Intel SGX to its defences."
tags: [hardware-security, interrupts, interrupt-latency, side-channels, nemesis, enclaves, trusted-execution, ibex, msp430]
series: "hardware-security"
series_order: 99
teaches: [hws-interrupt-latency-definition, hws-nemesis-mechanism, hws-latency-per-instruction-class]
mentions: [interrupt-latency, clint-mtime-mtimecmp, trap-lifecycle]
prerequisites: [hardware-defences-against-speculation, riscv-timers-clint-and-sstc]
merged_from: []
---

A trusted execution environment protects an enclave from the operating system, yet it still lets the operating system interrupt the enclave. The operating system schedules the processor and serves the devices, and an enclave that could never be interrupted could keep the processor for as long as it liked. Van Bulck, Piessens and Strackx showed in 2018 (ACM Conference on Computer and Communications Security) that the interruption itself leaks information. A processor takes an interrupt only once the instruction it is executing has completed, so the time from the interrupt request to the first instruction of the handler depends on which instruction was running and how far it had got. An attacker who controls the timer and the handler can read that time and learn, one instruction at a time, which way the enclave's code went. The authors named the attack Nemesis.

This chapter defines interrupt latency precisely, works out the latency each class of instruction produces on a small RISC-V core, and then follows Nemesis from its threat model to its published results on the Sancus embedded enclave and on Intel SGX. The experiments run on a small Python model of an in-order core with documented instruction timings. Three chapters build on this one: [single-stepping](/single-stepping-enclaves-and-mcus) repeats the measurement after every instruction, [the defence chapter](/defending-against-interrupt-attacks) removes the leak, and [the lab](/lab-interrupt-latency-on-picorv32) measures it in RTL simulation.

**Prerequisites:** [the RISC-V machine timer](/riscv-timers-clint-and-sstc#compare) (`mtime` and `mtimecmp`), [the life of a trap](/riscv-trap-causes#lifecycle), [what an operating system still controls around an enclave](/attacks-on-enclaves-controlled-channels#os-powers) and [variable-latency instructions](/timing-as-a-signal-and-cycle-counters#variable-latency).

## Interrupts wait for the instruction boundary {#boundary}

The whole attack rests on one rule of processor design. A program runs as a sequence of instructions, each fetched, decoded and executed. A device that needs attention, such as a timer that has reached its deadline, raises an interrupt request (IRQ). The processor does not stop in the middle of an instruction to serve it. When the current instruction has completed and before the next one is fetched, the processor checks for pending requests. If one is pending and enabled, it saves a minimal state (the program counter and a status register), loads the address of the interrupt service routine (ISR) from a table of vectors and continues there. The [chapter on memory and I/O](/memory-and-io-around-the-processor#vectored) introduces this sequence.

Texas Instruments lists the steps for its MSP430 microcontrollers, and the first one reads "Any currently executing instruction is completed." Intel states the same rule for its out-of-order x86 cores: interrupts are taken on an instruction boundary, located during the retirement phase of instruction execution. On RISC-V the rule shows in the trap registers. When a trap enters machine mode, `mepc` receives the address of the instruction that was interrupted. For an interrupt that is the first instruction that has not executed, and every instruction before it has completed. The handler returns with `mret` to that address, and the program continues as if nothing had happened.

The rule makes interrupts precise: the saved state is exactly the state between two instructions, so the handler can save it, inspect it and restore it. Its side effect is that an interrupt arriving during a long instruction must wait. A one-cycle `add` keeps it waiting for one cycle, while a 37-cycle division can keep it waiting for up to 37. Nemesis turns this waiting time into a signal.

The same rule sits under Meltdown, where a fault raised by a load is delivered only when the load retires and dependent instructions run in the meantime ([Meltdown and its relatives](/meltdown-and-fault-based-transients)). Nemesis needs much less than Meltdown. It works on any processor whose instructions can take more than one cycle and always run to completion, including cores with no pipeline, no cache and no speculation.

> [!DEEPER] Going deeper
> Waiting is one of three things a core can do with a long instruction. Arm's Cortex-M0 abandons a multi-cycle instruction when an interrupt arrives and executes it again after the handler; the Nemesis authors note that such a core is immune to the latency channel of this chapter, though it still leaks through the number of interrupts a run can take, which [single-stepping](/single-stepping-enclaves-and-mcus#counting) exploits. The [M-Step section](/single-stepping-enclaves-and-mcus#m-step) of the next chapter shows that a Cortex-M33, which abandons only some of its instructions, still leaks through latency. A core can also stop in the middle and resume later. Ibex, the open RISC-V core used below, abandons and replays its Zcmp push and pop instructions (which expand into several loads and stores) when an interrupt comes before their commit sequence, and holds interrupts off during the commit sequence so that it appears atomic. Finally, on RISC-V the timer's request may reach the core a little late: the privileged specification guarantees that a change in the comparison `mtime >= mtimecmp` is reflected in the pending bit `MTIP` eventually, but not necessarily immediately. On a simple design that delay is a constant, which an attacker measures once and subtracts.

<Quiz id="q1" />

## Interrupt latency: the wait plus the entry {#definition}

Nemesis defines **interrupt latency** as the number of clock cycles between the arrival of the IRQ and the execution of the first instruction of the ISR. It has two parts, drawn in Figure 1.

1. **The wait** $w$: the cycles the instruction in flight still needs after the request arrives.
2. **The entry** $H$: the fixed work of taking the interrupt once that instruction has completed. The core saves the program counter and the status, fetches the vector and refills its pipeline with the first instruction of the handler. An enclave processor also stores and clears the enclave's registers. All of this is the same for every interrupt.

$$
L = w + H
$$

Take an instruction that needs $n$ cycles and occupies cycles $s$ to $s + n - 1$. The model in this chapter follows the Nemesis paper: a request that becomes pending in cycle $a$ is taken when the instruction running in cycle $a$ completes. That instruction ends with cycle $s + n - 1$, so

$$
w = s + n - a, \qquad 1 \le w \le n.
$$

A request in the first cycle of the instruction waits $n$ cycles, and a request in its last cycle waits 1.

**Example.** A 3-cycle multiply occupies cycles 1000, 1001 and 1002 of a core whose entry takes $H = 3$ cycles. The timer's request arrives in cycle 1001. The wait is $w = 1000 + 3 - 1001 = 2$, so the first handler instruction executes in cycle $1001 + 2 + 3 = 1006$ and the latency is $L = 2 + 3 = 5$ cycles. A request in cycle 1000 would see $L = 6$, and one in cycle 1002 would see $L = 4$.

![A row of cycle boxes numbered 999 to 1006. Cycle 999 holds the previous instruction, cycles 1000 to 1002 hold a 3-cycle mul, cycles 1003 to 1005 are shaded as the entry H = 3, and cycle 1006 holds the first handler instruction. A red arrow marks the IRQ arriving in cycle 1001. Below, a bracket from cycle 1001 to the end of the mul is labelled wait w = 2, a bracket over cycles 1003 to 1005 is labelled entry H = 3, and a long bracket from cycle 1001 to the start of cycle 1006 is labelled latency L = 5.](figures/latency-timeline.svg)

*Figure 1. An interrupt that arrives in the second cycle of a 3-cycle multiply waits 2 cycles for it to complete and then 3 cycles of entry, a latency of 5.*

The attacker never sees $w$ directly. It knows $a$, because it programmed the timer, and it reads a cycle counter as the first instruction of its handler. On the MSP430 of the Nemesis paper this is simple: the counter `TAR` of the Timer_A peripheral restarts from zero when it raises the interrupt, so reading `TAR` in the handler gives the latency directly. On RISC-V the handler would read `mtime` and subtract the deadline it wrote to `mtimecmp`, which counts cycles on a platform where `mtime` ticks once per core cycle. The cycle counter `mcycle` runs from a different starting point, and often on a different clock, so it cannot be subtracted from an `mtimecmp` deadline directly. Both readings carry constant offsets, such as the counter read itself and the delay before the request reaches the core, so attackers compare latencies instead of reading them as absolute numbers: two measurements on the same core differ by exactly the difference of their waits, because $H$ and the offsets cancel.

In the Python model, a program is a list of instructions with their cycle counts, and `latency` finds the instruction running in cycle `a` and adds $H$ to the cycles it still needs.

```python id="model"
def latency(prog, a, H):
    """IRQ pending in cycle a: wait for the instruction running in cycle a, then H cycles of entry."""
    end = 0
    for name, n in prog:
        end += n                     # this instruction occupies cycles end - n to end - 1
        if a < end:
            return (end - a) + H     # the wait w = end - a lies between 1 and n
    return None                      # the program has already finished
```

> [!DEEPER] Going deeper
> Vendors use the words differently. The MSP430 user's guide says that "the interrupt latency is 6 cycles", counted from the acceptance of the request, which happens after the current instruction has completed. Those 6 cycles are $H$ in this chapter's terms, and the latency an attacker measures is the wait plus 6. A real-time designer cares about the worst case, the entry plus the longest instruction. MSP430 instructions take 1 to 6 cycles depending on their addressing modes, so in this model a request can wait up to $6 + 6 = 12$ cycles before the handler starts. When a datasheet quotes an interrupt latency, check whether it means the best case from acceptance or the worst case from arrival.

<Quiz id="q2" />

## Latency per instruction class {#classes}

To read a measurement, the attacker must know what each kind of instruction does to the latency. On a simple core the wait depends on the class of the interrupted instruction, and for some classes on its operands. Ibex, a small open-source RISC-V core maintained by lowRISC (introduced with the [other open cores](/open-riscv-cores-for-security-research)), documents its timings. It has two pipeline stages, fetch and decode-execute. Every instruction spends at least one cycle in the decode-execute stage, and a multi-cycle instruction stalls that stage until it finishes. With the fast multiplier and a memory that answers in one cycle, the documentation gives these cycle counts:

- integer computation and CSR access: 1 cycle;
- loads and stores: at least 2 cycles, one of them waiting for the memory's response (a slower memory adds more);
- `mul`: 3 cycles, and `mulh`: 4;
- division and remainder: 37 cycles, but 2 when the divisor is 0;
- a conditional branch: 1 cycle when it is not taken, at least 3 when it is taken;
- a jump: at least 2 cycles.

The program below applies the model to one instruction of each class and raises the IRQ in each of its cycles. The entry cost of $H = 3$ cycles is the model's assumption; the real value depends on the core and cancels whenever two latencies are compared.

```python title="classes.py" id="classes"
from latmodel import IBEX, latency

H = 3
print(f"class          cycles  wait   latency (H = {H})")
for name, n in IBEX.items():
    lats = [latency([(name, n)], a, H) for a in range(n)]   # one IRQ in each cycle of the instruction
    wait = f"1-{n}" if n > 1 else "1"
    span = f"{min(lats)}-{max(lats)}" if n > 1 else f"{lats[0]}"
    print(f"{name:14} {n:6}  {wait:5}  {span}")
```

```text id="classes-out"
class          cycles  wait   latency (H = 3)
add                 1  1      4
csrr                1  1      4
lw                  2  1-2    4-5
sw                  2  1-2    4-5
mul                 3  1-3    4-6
mulh                4  1-4    4-7
div                37  1-37   4-40
div by 0            2  1-2    4-5
beq not taken       1  1      4
beq taken           3  1-3    4-6
jal                 2  1-2    4-5
```

<details><summary>Full program</summary>

```python title="latmodel.py" id="latmodel-full"
"""The toy core of the chapter: instruction cycle counts and the interrupt latency L = w + H.

Model assumptions: an interrupt request that becomes pending in cycle a is taken when the instruction running in
cycle a completes (instructions are never abandoned); the core then spends a fixed H cycles entering the handler,
the same for every interrupt. Cycle counts are fixed per instruction. Nothing is random.
"""


def latency(prog, a, H):
    """IRQ pending in cycle a: wait for the instruction running in cycle a, then H cycles of entry."""
    end = 0
    for name, n in prog:
        end += n                     # this instruction occupies cycles end - n to end - 1
        if a < end:
            return (end - a) + H     # the wait w = end - a lies between 1 and n
    return None                      # the program has already finished


# Ibex (two-stage pipeline, fast multiplier, memory that answers in one cycle): cycles per instruction
IBEX = {"add": 1, "csrr": 1, "lw": 2, "sw": 2, "mul": 3, "mulh": 4, "div": 37,
        "div by 0": 2, "beq not taken": 1, "beq taken": 3, "jal": 2}
```

</details>

Figure 2 draws the same ranges. Three observations decide what an attacker can read from one measurement.

1. **A high latency names a long instruction.** Every instruction ends with a wait of 1, so a latency of $H + 1 = 4$ fits all of them. A latency of 5 or more means the interrupt landed in a load, a store, a multiply, a division, a taken branch or a jump, and only a division produces a latency above 7.
2. **A low latency is ambiguous.** The attacker learns most when it knows the code and chooses the cycle, so that the instructions that could be running in that cycle have different remaining times.
3. **Operands can change the timing of a class.** A division by 0 takes 2 cycles instead of 37, so one interrupt in the first cycle of a division tells whether the divisor was zero: the wait is 2 or 37. A taken branch needs 2 cycles more than a branch that falls through, so the branch itself reveals its direction. Ibex's slow multiplier option, which takes a number of cycles that grows with the logarithm of the second operand, would leak part of that operand as well.

![A horizontal range chart with one row per instruction class: add, csrr, lw, sw, mul, mulh, div by 0, beq not taken, beq taken, jal and div. Each row has a bar from latency 4 to the class's highest latency: 4 for add, csrr and the branch not taken; 5 for lw, sw, div by 0 and jal; 6 for mul and the taken branch; 7 for mulh. The div row has a bar that runs off the right edge with an arrow and the label up to 40. A dashed line at latency 4 is labelled as the last cycle of every instruction.](figures/class-latency.svg)

*Figure 2. The latencies each instruction class can produce on the Ibex model with an entry cost of 3 cycles. Every class reaches down to 4; only long instructions reach higher.*

On a core with fixed instruction timings, an interrupt in cycle $a$ reveals the distance from $a$ to the next instruction boundary. Plotted against $a$ over a stretch of code, the latency forms a sawtooth whose teeth are as wide as the instructions, which [the lab](/lab-interrupt-latency-on-picorv32#sawtooth) measures on a RISC-V core in RTL simulation.

Ibex offers [a mode](/mcu-timing-countermeasures#dit) that removes part of this table. With the `data_ind_timing` bit set in its `cpuctrl` register, branches take the same time whether taken or not, and the early completion of a division by zero, or of a multiplication by zero or one, is switched off. The operand-dependent rows disappear. The class-dependent ones remain, since a division still takes longer than an addition, so code that must hide a secret has to keep its sequence of instructions independent of that secret as well. On a large out-of-order core the wait also depends on caches and translation, which the [SGX section](#sgx) shows.

<Quiz id="q3" />

## The Nemesis attacker {#threat-model}

Nemesis targets enclaves: protected modules whose code and data the operating system cannot read, on a processor where the operating system still manages time and devices. The attacker of the paper, drawn in Figure 3:

- has the victim's compiled code, which is the usual case for enclaves;
- controls the operating system and the unprotected part of the application, so it can configure timers, load drivers, change firmware settings and decide scheduling;
- can interrupt the enclave, several times within one run if it likes, and resume it, while the hardware (or a small trusted layer) saves and clears the enclave's registers so that the handler learns nothing from them;
- on SGX, can make the enclave process the same secret input again and again.

It cannot read enclave memory and needs no physical access. This is the attacker of the [controlled-channel attacks](/attacks-on-enclaves-controlled-channels#controlled-channel), which read page faults, now holding a timer instead.

The paper lists three requirements: control flow that depends on the secret, with at least one instruction that takes a different time on the two paths; a timer that can raise an interrupt in an exact cycle; and a counter that ticks every cycle. A secret operand of a variable-latency instruction serves as well as a secret branch, as the division by zero in the [last exercise](#exercise) shows. The hard part in practice is the timer value, because the attacker must predict how many cycles pass between programming the timer and reaching the instruction of interest. On the MSP430 timing is deterministic, and the authors measured it with a "spy": a copy of the victim module changed to store `TAR` right after the conditional jump of interest. That reading, plus fixed constants, set the timer for the real victim.

![Two dashed regions, one above the other. The upper region, labelled attacker controls, holds four boxes: the operating system, the untrusted app, a timer that picks cycle a, and an ISR that reads a counter. The lower region, labelled protected: the attacker cannot read it, holds the enclave with its secret code and data, and the secure IRQ logic that saves and clears the registers. A dark arrow from the operating system to the enclave is labelled call, resume. A red arrow from the timer to the secure IRQ logic is labelled IRQ in cycle a. A blue arrow from the secure IRQ logic up to the ISR is labelled after L cycles.](figures/threat-model.svg)

*Figure 3. The Nemesis threat model. The attacker owns everything outside the enclave, including the timer and the handler, and learns only when the handler starts.*

The same threat model fits other platforms. In the [TrustZone-M model](/single-stepping-enclaves-and-mcus#m-step) of Arm microcontrollers, the attacker controls the non-secure world, including timers that can preempt the secure world, and may get only a single run of the victim. On a RISC-V microcontroller whose trusted domain is isolated with [PMP](/riscv-pmp), whether untrusted code can own a timer interrupt that preempts the trusted code depends on how the platform routes its interrupts. Machine-mode firmware that keeps `mtimecmp` to itself and forwards only coarse ticks denies the attacker cycle-exact interrupts, so the routing must be checked before a Nemesis threat is claimed.

<Quiz id="q4" />

## A balanced password check that still leaks {#bsl}

The first Nemesis target was real code: the password check of the MSP430 serial bootstrap loader (BSL), which runs at reset and allows firmware updates in the field. Its sensitive commands are protected by a 32-byte password. Its comparison loop was known to leak through its total running time, because a wrong byte executed one extra instruction that sets a bit to record the failure. The standard fix is to balance the branch by giving the other path no-ops that take the same time. The Nemesis authors ran the balanced loop in a [Sancus](/microcontroller-tees#sancus) enclave, on the openMSP430-based design to which they had added secure interrupts.

Here is the loop body with the cycle counts from Texas Instruments' user's guide, and the sweep over the 8 cycles of one iteration:

```python id="bsl-key"
H = 6                                    # MSP430: accepting an interrupt takes 6 cycles
WRONG = [("cmp.b @r6+, r12", 2), ("jz 1f", 2), ("bis #0x40, r11", 2), ("jmp 2f", 2)]
RIGHT = [("cmp.b @r6+, r12", 2), ("jz 1f", 2)] + [("nop", 1)] * 4

print("IRQ cycle  wrong byte  right byte")
for a in range(8):
    print(f"{a:9}  {latency(WRONG, a, H):10}  {latency(RIGHT, a, H):10}")
```

`cmp.b` compares the byte that `r6` points to with the byte in `r12` and takes 2 cycles. `jz` jumps when they are equal, and every MSP430 jump takes 2 cycles, taken or not. A wrong byte falls through to `bis` (bit set, 2 cycles with an immediate operand) and a 2-cycle `jmp` over the no-ops. A right byte runs four 1-cycle `nop`s. Both paths take $2 + 2 = 4$ cycles after the jump, so both iterations take 8 cycles and the total time says nothing. The entry cost is the user's guide's 6 cycles. The full program below also runs the byte-by-byte attack described at the end of this section, which prints the last line of the output:

```text id="bsl-out"
IRQ cycle  wrong byte  right byte
        0           8           8
        1           7           7
        2           8           8
        3           7           7
        4           8           7
        5           7           7
        6           8           7
        7           7           7
recovered 3a 07 c1 5e in 356 calls
```

<details><summary>Full program</summary>

```python title="bsl.py" id="bsl-full"
"""Nemesis on the balanced bootstrap-loader password check (MSP430 cycle counts, entry cost H = 6)."""
from latmodel import latency

H = 6                                    # MSP430: accepting an interrupt takes 6 cycles
WRONG = [("cmp.b @r6+, r12", 2), ("jz 1f", 2), ("bis #0x40, r11", 2), ("jmp 2f", 2)]
RIGHT = [("cmp.b @r6+, r12", 2), ("jz 1f", 2)] + [("nop", 1)] * 4

print("IRQ cycle  wrong byte  right byte")
for a in range(8):
    print(f"{a:9}  {latency(WRONG, a, H):10}  {latency(RIGHT, a, H):10}")

# The attack on a toy 4-byte password: one call and one IRQ per guess, in cycle 4 of the byte's iteration.
SECRET = [0x3A, 0x07, 0xC1, 0x5E]
known, calls = [], 0
for i in range(len(SECRET)):
    for g in range(256):
        guess = known + [g] + [0] * (len(SECRET) - i - 1)
        prog = sum((RIGHT if x == s else WRONG for x, s in zip(guess, SECRET)), [])
        calls += 1
        if latency(prog, 8 * i + 4, H) == H + 1:     # 1 cycle of wait: the nop, so the byte is right
            known.append(g)
            break
print("recovered", " ".join(f"{b:02x}" for b in known), "in", calls, "calls")
```

</details>

In cycle 4, the first cycle after the jump, the request meets either the 2-cycle `bis` or a 1-cycle `nop`, so the latency is $2 + 6 = 8$ or $1 + 6 = 7$ (Figure 4). Cycle 6 gives the same difference, the 2-cycle `jmp` against the third `nop`. Every other cycle gives equal latencies.

![Two strips of 8 cycles numbered 0 to 7. In both, cmp.b fills cycles 0 and 1 and jz fills cycles 2 and 3. In the wrong-byte strip, bis fills cycles 4 and 5 and jmp fills cycles 6 and 7. In the right-byte strip, four nops fill cycles 4 to 7. A red arrow marks the IRQ arriving at the start of cycle 4, and the instruction it meets is outlined in red: bis in one strip, the first nop in the other. To the right of each strip the latency is written as wait plus entry: 2 + 6 = 8 for the wrong byte and 1 + 6 = 7 for the right byte.](figures/bsl-nemesis.svg)

*Figure 4. The balanced bootstrap-loader loop. Both paths take 8 cycles, but an interrupt in cycle 4 waits 2 cycles for bis and 1 cycle for the nop.*

Balancing makes the sum of each path's cycle counts equal. A latency measurement in cycle $a$ finds the next instruction boundary after $a$, and the boundaries of a path are the partial sums of its cycle counts. The wrong path has boundaries 2 and 4 cycles after the jump, the right path 1, 2, 3 and 4. Two paths look the same to every single measurement only if all their boundaries coincide, which means that they execute the same sequence of instruction lengths. In the paper's words, the hardened routine closed the timing channel at the level of the assembly code and opened a new one at the microarchitectural level. [The lab](/lab-interrupt-latency-on-picorv32#balanced-branch) reproduces the effect on a RISC-V core in RTL simulation.

The attacker recovers the password one byte at a time. To test a guess for byte $i$, it fills in the bytes it already knows, puts the guess in position $i$, calls the enclave and raises the IRQ in cycle 4 of iteration $i$. Every iteration takes 8 cycles, so that cycle is $8i + 4$ cycles after the loop starts. A latency of 7 means that the guess is right, and one interrupt per guess is enough, as the paper reports. The second half of the program runs this attack on a toy 4-byte password and finds it in 356 calls. For the real 32-byte password the worst case is $32 \times 256 = 8192$ calls, against $256^{32} = 2^{256}$ possible passwords for a blind search, so an exponential search becomes a linear one.

The authors also attacked [a secure keypad](/bus-contention-and-dma-timing-channels#keypad) on Sancus. An enclave polls a 16-bit key state from a driver enclave and handles each bit in a loop, and the code that depends on the bit runs two 1-cycle instructions followed by either a 1-cycle `tst` or a 2-cycle `cmp`. An IRQ two cycles after the conditional jump in each iteration read every bit, so the attack recovered all key presses from one run of the enclave with at most 16 interrupts. One run matters for input such as a PIN typed by a person, which an attacker cannot make the victim repeat. The next section builds this kind of attack on the RISC-V model.

<Quiz id="q5" />

## Reading a secret branch from one run {#reconstruct}

The enclave in this section scans a 16-bit secret in register `a0`, one bit per loop iteration, using the Ibex timings. It tests the low bit and runs one of two paths that its programmer balanced to the same total.

| Bit | Instructions (cycles) | Total |
|---|---|---|
| 1 | `andi` (1), `beqz` not taken (1), `mul` (3), `j` (2) | 7 |
| 0 | `andi` (1), `beqz` taken (3), `add`, `add`, `add` (1 each) | 7 |

Both paths continue with `srli` and `addi` (1 cycle each) and the loop's taken branch `bnez` (3), so every iteration takes 12 cycles whatever the bit and the total running time hides the secret. The program first sweeps the 12 offsets of one iteration for both bit values, then attacks a whole run.

```python id="keyscan-key"
H, P = 3, 12                              # entry cost; cycles per loop iteration
ONE = [("andi t1, a0, 1", 1), ("beqz t1, zero", 1), ("mul a2, a2, a3", 3), ("j join", 2)]
ZERO = [("andi t1, a0, 1", 1), ("beqz t1, zero", 3)] + [("add a4, a4, a5", 1)] * 3
TAIL = [("srli a0, a0, 1", 1), ("addi t2, t2, -1", 1), ("bnez t2, loop", 3)]


def run(secret, bits=16):
    return sum(((ONE if secret >> i & 1 else ZERO) + TAIL for i in range(bits)), [])


print("offset  bit 1  bit 0")
for o in range(P):
    l1, l0 = latency(run(1, 1), o, H), latency(run(0, 1), o, H)
    print(f"{o:6}  {l1:5}  {l0:5}" + ("  differ" if l1 != l0 else ""))

SECRET = 0xB38D
lats = [latency(run(SECRET), P * i + 1, H) for i in range(16)]   # IRQ in offset 1 of iteration i
bits = [1 if lat == H + 1 else 0 for lat in lats]
print("latencies", lats)
print("recovered", hex(sum(b << i for i, b in enumerate(bits))), "with", len(lats), "interrupts")
```

```text id="keyscan-out"
offset  bit 1  bit 0
     0      4      4
     1      4      6  differ
     2      6      5  differ
     3      5      4  differ
     4      4      4
     5      5      4  differ
     6      4      4
     7      4      4
     8      4      4
     9      6      6
    10      5      5
    11      4      4
latencies [4, 6, 4, 4, 6, 6, 6, 4, 4, 4, 6, 6, 4, 4, 6, 4]
recovered 0xb38d with 16 interrupts
```

<details><summary>Full program</summary>

```python title="keyscan.py" id="keyscan-full"
"""Reading a 16-bit secret from one run of a balanced loop: one IRQ per iteration (Ibex cycle counts, H = 3)."""
from latmodel import latency

H, P = 3, 12                              # entry cost; cycles per loop iteration
ONE = [("andi t1, a0, 1", 1), ("beqz t1, zero", 1), ("mul a2, a2, a3", 3), ("j join", 2)]
ZERO = [("andi t1, a0, 1", 1), ("beqz t1, zero", 3)] + [("add a4, a4, a5", 1)] * 3
TAIL = [("srli a0, a0, 1", 1), ("addi t2, t2, -1", 1), ("bnez t2, loop", 3)]


def run(secret, bits=16):
    return sum(((ONE if secret >> i & 1 else ZERO) + TAIL for i in range(bits)), [])


print("offset  bit 1  bit 0")
for o in range(P):
    l1, l0 = latency(run(1, 1), o, H), latency(run(0, 1), o, H)
    print(f"{o:6}  {l1:5}  {l0:5}" + ("  differ" if l1 != l0 else ""))

SECRET = 0xB38D
lats = [latency(run(SECRET), P * i + 1, H) for i in range(16)]   # IRQ in offset 1 of iteration i
bits = [1 if lat == H + 1 else 0 for lat in lats]
print("latencies", lats)
print("recovered", hex(sum(b << i for i, b in enumerate(bits))), "with", len(lats), "interrupts")
```

</details>

The sweep finds four offsets at which one IRQ separates the two bit values: 1, 2, 3 and 5. At offset 1, a 1 bit meets the not-taken branch in its only cycle and a 0 bit meets the first cycle of the 3-cycle taken branch, a difference of 2 cycles. The branch itself differs here, which is why no padding of the paths after a branch can balance it on a core where taken branches are slower. Offsets 2 and 3 compare the `mul` with the rest of the taken branch, and offset 5 compares the `j` with an `add`.

The attacker programs the timer for offset 1 of the first iteration, reads the latency in its handler, resumes the enclave and programs the next interrupt for offset 1 of the next iteration. Because every iteration takes 12 cycles, iteration $i$ starts $12i$ cycles after the first one, and the model raises the IRQ in cycle $12i + 1$. The 16 latencies read 4 for a 1 bit and 6 for a 0 bit, and they give back the secret 0xB38D from one run and 16 interrupts (Figure 5). The model counts enclave cycles only, so the time spent in the handler does not shift the enclave's schedule, which holds on an in-order core without caches such as the MSP430 of the Sancus attacks.

![A plot of 16 latency points, one per loop iteration numbered 0 to 15 from left to right. Each point sits either at latency 4 or at latency 6, and under each point the recovered bit is printed: 1 for latency 4 and 0 for latency 6. Read from iteration 0 the bits are 1, 0, 1, 1, 0, 0, 0, 1, 1, 1, 0, 0, 1, 1, 0, 1. A caption line under the plot gives the secret, 0xB38D, with bit 0 on the left.](figures/key-recovery.svg)

*Figure 5. One run of the balanced loop with one interrupt per iteration. A latency of 4 is a 1 bit and a latency of 6 is a 0 bit.*

<Quiz id="q6" />

## Interrupt latency on a noisy core: Intel SGX {#sgx}

An SGX enclave runs on an out-of-order x86 core with caches, translation buffers and predictors. An interrupt during enclave execution triggers an asynchronous enclave exit (AEX): microcode saves the enclave's registers inside the enclave, replaces them with synthetic values and passes control to the operating system's handler ([SGX entry and exit](/intel-sgx-enclaves-and-measurement#entry-exit-aex)). Nemesis measured latencies with an extension of [SGX-Step](/single-stepping-enclaves-and-mcus#stepping-loop), a framework by the same authors (SysTEX workshop, 2017) that programs the local APIC timer from user space so that the interrupt arrives in the first enclave instruction after `eresume`, with a reported probability above 97%. The extension delivers the interrupt straight to a user-space handler that reads the time-stamp counter as its first instruction. The measured path then contains only three unprotected instructions, the enclave instruction of interest and the AEX microcode. Interrupts that arrive before any enclave instruction runs (fewer than 3%) are recognised through the accessed bit of the enclave code page's page-table entry and discarded; [single-stepping](/single-stepping-enclaves-and-mcus#one-instruction) treats these zero-steps.

The authors single-stepped an enclave that executes 10,000 copies of one instruction and reported these results.

- **Instruction type.** `rdrand` and some floating-point instructions such as `fscale` stand out clearly from `nop` or `add`, which are hard to tell apart because each is one micro-operation. Even `lfence`, which Intel recommends after sensitive branches against Spectre, can be separated from `nop` and `add` on average.
- **Operands.** With a fixed divisor, the latency of `div` grows with the dividend, so interrupt latency leaks the operands of variable-latency instructions, one instruction at a time.
- **Caches.** Stores show a second, slower peak that the authors attribute to data-cache write misses, and a load whose line was flushed beforehand has a much higher latency.
- **Address translation.** Flushing the cache line that holds the page-table entry of the code page raises the latency of even a `nop`.

These latencies are noisy and roughly normally distributed, so one measurement is unreliable. The authors cut the noise with the operating system's powers (hyper-threading and frequency scaling switched off, the enclave pinned to its own core) and then combined measurements of the same instruction from repeated runs, using the median to resist outliers. On code hardened with Zigzagger, a compiler defence that replaces a secret branch with a conditional move and a trampoline of jumps, the secret-dependent sequence was only 4 instructions long and fitted in one cache line. The third instruction (`jmp` on one path, `cmp` on the other) separated the paths, and as few as 10 enclave calls sufficed. In the SDK's binary search, a high-latency instruction appeared 4 interrupts after the comparison on the left branch and 6 interrupts after it on the right branch, which revealed the path within a single cache line.

Why the median helps can be seen in a small simulation. Two instructions differ by 10 cycles, every latency carries Gaussian noise with a standard deviation of 6 cycles, and in 2% of interrupts an unrelated event adds 300 cycles. The attacker averages $n$ runs, with the mean or the median, and compares the result with the midpoint:

```text id="noise-out"
n =  1: error with the mean 0.201, with the median 0.202
n =  3: error with the mean 0.092, with the median 0.116
n = 10: error with the mean 0.100, with the median 0.018
n = 30: error with the mean 0.220, with the median 0.000
```

<details><summary>Full program</summary>

```python title="noise.py" id="noise-full"
"""A noisy core: two instructions whose latencies differ by DELTA cycles, told apart from n repeated runs.

Model assumptions (simulated, seeded with 2026): each latency is BASE (+ DELTA for the slow instruction) plus
Gaussian noise with standard deviation SIGMA; in 2% of interrupts an unrelated event adds OUTLIER cycles. The
attacker compares the mean or the median of n latencies with the midpoint BASE + DELTA / 2.
"""
import random
import statistics

rng = random.Random(2026)
BASE, DELTA, SIGMA = 100, 10, 6
OUTLIER_P, OUTLIER = 0.02, 300


def sample(slow):
    x = BASE + (DELTA if slow else 0) + rng.gauss(0, SIGMA)
    return x + (OUTLIER if rng.random() < OUTLIER_P else 0)


def error_rate(n, stat, trials=4000):
    wrong = 0
    for t in range(trials):
        slow = t % 2 == 1
        wrong += (stat([sample(slow) for _ in range(n)]) > BASE + DELTA / 2) != slow
    return wrong / trials


for n in (1, 3, 10, 30):
    mean, median = error_rate(n, statistics.mean), error_rate(n, statistics.median)
    print(f"n = {n:2}: error with the mean {mean:.3f}, with the median {median:.3f}")
```

</details>

The median's error falls from 0.202 to 0.000 over 4,000 trials as $n$ grows to 30. The mean improves at first and then gets worse, because more runs make an outlier among them likely: with 30 runs the chance is $1 - 0.98^{30} \approx 0.45$. A single 300-cycle outlier moves the mean by 10 cycles, which pushes the mean of the fast instruction past the midpoint (the slow instruction's mean only moves further from it). Half the trials use the fast instruction, so the mean's error approaches $0.45 / 2 \approx 0.23$, close to the 0.220 measured. These numbers are simulated; the published SGX results above are the authors' measurements.

Interrupt latency complements the older enclave channels. Page faults reveal accesses at the granularity of a 4 KiB page without noise, cache attacks reveal 64-byte lines, and interrupt latency reveals single instructions with noise. The authors suggest combining them for large data: pages first, then cache lines within a page, then the comparisons within a line from latency.

<Quiz id="q7" />

## Defences and what they cost {#defences}

Each defence removes one of the attack's requirements, and each has a price. The [defence chapter](/defending-against-interrupt-attacks) develops the hardware ones in full.

1. **Remove secret-dependent control flow in software.** Code without secret branches and without variable-latency instructions on secrets gives every interrupt the same wait on every input. Texas Instruments removed the branch from the BSL comparison from version 3 onwards, ORing together the XOR of each pair of bytes, which is the [constant-time comparison](/constant-time-programming#compare). A compiler can do the same by if-conversion, turning branches into [branchless selection](/constant-time-programming#select). This works on existing hardware, but it requires knowing which data is secret, which is hard to say outside cryptography, and the Nemesis authors note that if-conversion has a significant performance cost.
2. **Make instruction timing independent of data.** Ibex's data-independent timing mode removes the operand-dependent cases, as described in [the class section](#classes). It leaves the class-dependent ones, so it complements the software rule and does not replace it.
3. **Make the interrupt latency constant.** The hardware pads every interrupt to the worst case. Busi and colleagues (IEEE Computer Security Foundations Symposium, 2020) showed that padding is needed both at entry and on return to the enclave and proved their SancusV design secure in a formal model; it grew Sancus from 1,239 to 1,499 slice registers and from 2,712 to 2,854 LUTs on an FPGA, most of it for saving the processor state. The [padding sections](/defending-against-interrupt-attacks#entry-padding) work it through.
4. **Abandon the instruction.** A core that drops the running instruction and restarts it after the handler, as the Cortex-M0 does, has no wait to measure. It still lets an attacker [count how many interrupts a run can take](/single-stepping-enclaves-and-mcus#counting), which leaks in the balanced BSL loop, where the two paths have 2 and 4 instructions. The Nemesis authors conclude that constant-time interrupt logic is necessary but not sufficient.
5. **Detect the attack.** An enclave that knows when it is interrupted can stop when interrupts come too often. Interrupts also happen for benign reasons, though, and on Sancus a single interrupt already leaks a password byte, so an attacker can stay under any threshold. On SGX, [proposals that use transactional memory](/single-stepping-enclaves-and-mcus#defences) to notice interrupts depend on a feature that some processors lack, cost performance and decide by heuristics.

A defence is evaluated the way the model attacks: raise the interrupt in every cycle of every path, compare what the attacker sees, and require equality, as [the defence chapter's evaluation](/defending-against-interrupt-attacks#evaluation) does for the toy core and the lab does in RTL. A proof over a cycle-level model covers what that model contains and no more. When Bognar, Van Bulck and Piessens later compared the SancusV implementation with its model, they found several differences, and each one led to a leak.

<Quiz id="q8" />

## A last exercise {#exercise}

An enclave on the Ibex model ($H = 3$) executes `div a0, a1, a2` with a secret divisor in `a2`. The attacker raises one IRQ in the first cycle of the division. What latencies does it see for a divisor of 0 and for any other divisor, and what changes when the data-independent timing mode is on?

> [!SOLUTION] Show solution
>
> 1. An IRQ in the first cycle of an $n$-cycle instruction waits $w = n$ cycles.
> 2. A divisor of 0 makes the division take 2 cycles, so
>
>    $$
>    L = 2 + 3 = 5.
>    $$
>
> 3. Any other divisor makes it take 37 cycles, so
>
>    $$
>    L = 37 + 3 = 40.
>    $$
>
> 4. One interrupt therefore tells whether the divisor was zero, with a margin of $40 - 5 = 35$ cycles.
> 5. With data-independent timing, the early completion of a division by zero is switched off and every division takes 37 cycles, so both cases give $L = 40$. A division can still be told apart from a shorter instruction in the same position, so the code must not choose between a division and something else on the secret either.

The next chapter, [single-stepping](/single-stepping-enclaves-and-mcus), raises an interrupt after every instruction of the victim instead of one per secret, and reads the whole latency trace, the instruction count of each path and the page-table channel together.

## Sources {#sources}

- Van Bulck, Piessens and Strackx, "Nemesis: Studying Microarchitectural Timing Leaks in Rudimentary CPU Interrupt Logic", ACM CCS 2018.
- Van Bulck, Piessens and Strackx, "SGX-Step: A Practical Attack Framework for Precise Enclave Execution Control", SysTEX 2017.
- Busi et al., "Provably Secure Isolation for Interruptible Enclaved Execution on Small Microprocessors", IEEE CSF 2020.
- Bognar, Van Bulck and Piessens, "Mind the Gap: Studying the Insecurity of Provably Secure Embedded Trusted Execution Architectures", IEEE S&P 2022.
- Rodrigues, Bognar, Pinto and Van Bulck, "M-Step: A Single-Stepping Framework for Side-Channel Analysis on TrustZone-M", USENIX Security 2026.
- Texas Instruments, MSP430x1xx Family User's Guide (interrupt processing and instruction cycles).
- lowRISC, Ibex documentation (pipeline details, the multiplier and divider, security features).
- The RISC-V Instruction Set Manual, Volume II: Privileged Architecture (machine timer registers and `mepc`).
