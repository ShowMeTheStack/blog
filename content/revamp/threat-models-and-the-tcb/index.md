---
title: "Threat Models, Attacker Capabilities and the Trusted Computing Base"
slug: "threat-models-and-the-tcb"
date: "2026-12-23"
updated: "2026-12-23"
description: "A security claim about hardware means something only once it says who the attacker is and what the defence relies on. This chapter teaches the parts of a threat model, a ladder of attacker capabilities, the trusted computing base and why it should be small, precise security properties, STRIDE and attack trees, and reads the guarantee of RISC-V PMP and three published threat models."
tags: [hardware-security, threat-model, trusted-computing-base, tcb, stride, attack-trees, pmp, security-properties]
series: "hardware-security"
series_order: 2
teaches: [hws-threat-model-parts, hws-attacker-capability-ladder, hws-trusted-computing-base, hws-tcb-size-argument, hws-security-property-statement, hws-stride-for-hardware, hws-in-scope-out-of-scope]
mentions: [hws-attack-surface-taxonomy, principle-of-least-privilege, protection-domains]
prerequisites: [what-is-hardware-security, riscv-privilege-levels]
merged_from: []
---

A sentence such as "this chip keeps the key safe" cannot be checked as it stands. A PMP configuration that stops a buggy application on a microcontroller does nothing against a DMA engine that copies memory on its own, and an enclave that resists a malicious operating system may fall to an attacker who can lower the supply voltage. Every security claim is relative to the attacker it considers, described by a **threat model**, and to the parts of the system it relies on, the **trusted computing base** (TCB).

The running example is a smart door lock built on a small RISC-V microcontroller with M and U modes, a keypad and a radio link to the owner's phone.

**Prerequisites:** [What hardware security is](/what-is-hardware-security) for the map of attack surfaces, and [RISC-V privilege levels](/riscv-privilege-levels) for M, S and U modes.

## The six parts of a threat model {#parts}

A threat model is a short, explicit description of the conflict a design is meant to win. Without it, two people can argue forever about whether a design is secure, each with a different attacker in mind; with it, a claim can be tested and defences chosen by what they stop. It has six parts.

1. **Assets**: what is worth protecting. For the lock these are the PIN, the key it shares with the owner's phone, the firmware, and the decision to open the door.
2. **Adversary goals**: what the attacker wants to do to the assets, best stated as [the property it wants to break](/what-is-hardware-security#assets). Learning the PIN breaks confidentiality, opening the door without the PIN breaks integrity of the decision, and keeping the owner out breaks availability. Authenticity (did this command come from the owner's phone?) and freshness (is it an old command replayed?) deserve their own entries.
3. **Capabilities**: what the attacker can **run** (no code, unprivileged code, privileged code on the device), **observe** (messages, timing, power, electromagnetic emanation) and **touch** (pins, the debug port, the power supply, the package, the design files).
4. **Trust assumptions**: what the defence relies on being correct. This is the TCB, plus assumptions about the environment, such as "keys were injected in a secure factory".
5. **Security property**: the precise statement that the defence promises, under the capabilities and trust assumptions above.
6. **Out of scope**: attacks the model names and deliberately excludes. The claim says nothing about them.

![Six boxes in two columns and three rows describe the smart door lock. Assets: the PIN and the radio key, the firmware, the decision to open. Adversary goals: open the door, learn the PIN, lock the owner out. Capabilities: a phone in radio range, an hour with the lock and cheap tools. Trust assumptions: boot ROM, M-mode firmware, core and PMP work as specified. Security property: only the right PIN opens, and the check's time does not depend on the PIN. Out of scope: opening the chip, a malicious foundry.](figures/threat-model-card.svg)

*Figure 1. A threat-model card for the smart door lock. Each box is one of the six parts.*

The card in Figure 1 puts a timing or power measurement in scope and opening the chip package out of scope. That is a judgment about who attacks door locks and what the product can afford.

When you read a paper, add two more slots: the **evidence** (a proof, a simulation, an experiment on a board) and the **claim**, the headline result, which must stay inside the six parts and be backed by the evidence. "Our isolation is secure" from a paper that assumed no physical access says more than the work shows.

<Quiz id="q1" />

## A ladder of attacker capabilities {#ladder}

Most disagreements hide in the capabilities. The ladder in Figure 2 extends [the opening chapter's positions](/what-is-hardware-security#logical-vs-physical) and orders attackers by how close they get to the hardware; each rung adds access and usually cost.

- **Remote network attacker.** Controls the messages to and from the device but runs nothing on it. Dolev and Yao gave the classic form of this attacker in 1983 (IEEE Transactions on Information Theory): it can read every message, drop it, replay it and inject messages of its own, but it cannot break the cryptographic primitives. Much of hardware security is about attackers who get around that last assumption by watching the endpoint compute.
- **Unprivileged code on the device.** Runs its own program next to the victim and reads timers. Cache attacks and Spectre live here.
- **Malicious OS or hypervisor.** Controls page tables, interrupts, scheduling, devices and often voltage and frequency. Enclaves and confidential virtual machines are built to resist this attacker, and since it programs the devices, a model that distrusts the OS must also distrust its DMA engines.
- **Physical, non-invasive.** Holds the device and measures power or electromagnetic emanation, or disturbs the clock and supply. Power analysis and glitching live here.
- **Physical, invasive.** Opens the package, probes internal wires and edits the circuit with a focused ion beam. [Semi-invasive attacks](/what-is-hardware-security#invasive), such as laser fault injection through the back of the opened chip, sit between this rung and the previous one.
- **Malicious designer or foundry.** Changes the circuit before it is built, for example by inserting a hardware Trojan.

![A ladder of six rungs from bottom to top. Remote network attacker: reads, drops, replays and injects messages. Unprivileged code on the device: runs code and reads timers, as in Spectre. Malicious OS or hypervisor: owns page tables, interrupts, DMA and voltage. Physical, non-invasive: measures power and glitches the clock, as in DPA. Physical, invasive: opens the chip and probes wires. Malicious designer or foundry: changes the circuit itself, as with Trojans. An arrow on the left points up and reads more access, higher cost.](figures/capability-ladder.svg)

*Figure 2. The attacker-capability ladder. Higher rungs need more access; the three upper rungs need the device or its design in hand.*

The ladder is a convenient ordering, but capabilities form a set, and sets are only partially ordered. A thief holding a stolen lock cannot run code on it, and a malicious app on the owner's phone never touches the lock, so neither attacker is stronger than the other. The precise rule: a defence shown secure against capability set $C$ is secure against any attacker whose capabilities are a subset of $C$, and the result says nothing about capabilities outside $C$. PMP on the lock stops a buggy radio stack in U-mode from reading the PIN; it does nothing against a probe on the power supply, or against M-mode firmware, which sits inside the TCB.

<Quiz id="q2" />

## The trusted computing base {#tcb}

The standard definition comes from the US national security glossary (CNSSI 4009, reproduced in NIST's glossary): the TCB is the "totality of protection mechanisms within a computer system, including hardware, firmware, and software, the combination responsible for enforcing a security policy". The term was made standard by the US Department of Defense's "Orange Book" of 1983.

Three consequences follow.

- **Trusted means relied on.** A component is in the TCB if a fault in it can break the policy, whether or not it deserves that trust.
- **The TCB belongs to a policy.** The TCB for "process A cannot read process B's memory" differs from the TCB for "the enclave's key stays secret from the operating system".
- **Hardware, microcode and firmware are in it.** Lists of trusted code tend to forget them, and many attacks in this course exploit them.

[Plundervolt](/what-is-hardware-security#faults) showed this: Intel SGX enclaves keep secrets from a malicious OS, but the OS could lower the core voltage through a software interface, and the undervolted CPU computed wrong results for multiplications and AES instructions inside enclaves, enough to recover keys. The enclave's TCB had silently included "the CPU computes correctly at every voltage the OS can choose". The fix was a microcode and BIOS update that lets the platform disable the voltage interface, with attestation reporting the setting. In 2021, Buhren, Jacob, Krachenfels and Seifert showed (ACM CCS) that voltage glitching of the AMD Secure Processor, the separate core whose firmware manages keys for AMD SEV, let them run their own code on it and extract its secrets. Every SEV guest trusts that firmware and that silicon.

Figure 3 draws the TCB of four systems for the policy "nobody outside can read or change the protected item".

![Four panels, each a stack of five layers; green layers are in the trusted computing base of the protected item. Process on a big OS: the protected item's own code inside; other processes outside; kernel with all drivers, firmware, and CPU, memory and devices inside. Virtual machine: the protected item's own code inside; other VMs outside; hypervisor, firmware and hardware inside. SGX enclave: the protected item's own code inside; OS, hypervisor and BIOS outside; Intel's enclaves and the CPU chip with its microcode inside; DRAM and the memory bus outside. CHERIoT compartment: the protected item's own code inside; other compartments and the scheduler outside; switcher, loader, allocator and the core's capability checks inside.](figures/tcb-four-systems.svg)

*Figure 3. The TCB of four systems. Green layers can break the policy if they fail; dashed layers can misbehave without breaking it.*

- **A process on a monolithic OS** trusts the whole kernel, every driver included, because a bug anywhere in kernel mode can read any process's memory, plus firmware and hardware.
- **A virtual machine** trusts the hypervisor, firmware and hardware. A microhypervisor keeps that small: NOVA's is about 9,000 lines (Steinberg and Kauer, EuroSys 2010).
- **An SGX enclave** trusts the CPU package (cores, caches and the memory encryption engine), its microcode, a few architectural enclaves that Intel signs for launch and attestation, and its own code. The OS, the hypervisor, the BIOS, DRAM and the memory bus are outside, which is why the original SGX design encrypts and authenticates enclave memory whenever it leaves the chip.
- **A CHERIoT compartment** trusts the core's capability checks and a small set of privileged software: the loader that runs at boot, the switcher that moves between compartments, and the memory allocator; the scheduler sees other threads' saved state only in sealed form, so it is trusted for availability alone. The CHERIoT RTOS paper (SOSP 2025) reports that the switcher, the most privileged component after boot, is about 355 assembly instructions.

In every panel the protected item's own code is in its TCB: a buffer overflow inside an enclave breaks its secrets, however strong the hardware boundary.

<Quiz id="q3" />

## Why a small TCB is better {#tcb-size}

Every line of TCB code is a place where a bug can break the policy, while code outside the TCB can be wrong without breaking it. A simple model makes the argument quantitative. Assume, purely as an illustration, that security-relevant bugs occur independently at a density of one per 1,000 lines; published defect densities vary by orders of magnitude, so only the shape of the result matters. A TCB of $L$ lines then holds on average

$$
\lambda = \frac{L}{1000}
$$

bugs, and the number of bugs follows a Poisson distribution, so the probability that it holds none is

$$
P(\text{no bug}) = e^{-\lambda}.
$$

- A hypothetical kernel with drivers of 20,000,000 lines holds about 20,000 expected bugs.
- A security monitor of 5,000 lines, the size of a small RISC-V enclave monitor, holds 5, and is bug-free with probability $e^{-5} \approx 0.0067$.
- A switcher of 355 instructions, counting each as a line, holds $0.355$, and is bug-free with probability $e^{-0.355} \approx 0.70$.

Expected bugs grow linearly with size, and the chance of having none falls exponentially. Small size also makes exhaustive review and formal proof possible. The seL4 microkernel, 8,700 lines of C and 600 lines of assembler, was formally verified in 2009 (Klein and co-authors, SOSP): a machine-checked proof shows that its C code implements its specification, which removes bugs of that kind altogether, under the proof's own assumptions about the compiler, the assembly code and the hardware. For RISC-V enclaves, a 2025 survey by Boubakri and Zouari reports monitors of 5,000 to 8,000 lines for Sanctum and Keystone, and cites estimates of millions of lines for typical TrustZone software stacks.

The argument has limits that an interviewer will probe.

- **Size is a proxy.** What matters is how many ways untrusted code can call in, how much state is shared and how much concurrency there is; a small TCB with a wide interface can be harder to get right than a larger one with a narrow interface.
- **Shrinking moves work outside, where it must be distrusted.** If an enclave asks the OS to allocate memory, the OS can lie. Checkoway and Shacham named these **Iago attacks** in 2013 (ASPLOS): a malicious kernel returns system-call results crafted to corrupt a process that believes them, for example a memory region that overlaps the process's own stack.
- **Hardware counts too.** A 355-instruction switcher rests on the core's capability checks, and an enclave on an out-of-order core trusts millions of logic gates of microarchitecture, the part that transient-execution attacks on SGX exploit.

**Problem.** A security monitor has 3,000 lines and links a 7,000-line cryptographic library. Using the illustrative density of one bug per 1,000 lines, find the probability that the TCB has no bug. Then the library is replaced by a hardware AES engine whose driver has 500 lines. Find the new probability, and say what the change added to the TCB.

> [!SOLUTION] Show solution
>
> 1. With the library, the TCB has $3000 + 7000 = 10000$ lines, so
>
>    $$
>    \begin{aligned}
>    \lambda &= \frac{10000}{1000} = 10,\\
>    P(\text{no bug}) &= e^{-10} \approx 0.000045 .
>    \end{aligned}
>    $$
>
> 2. With the engine, the software TCB has $3000 + 500 = 3500$ lines, so
>
>    $$
>    \begin{aligned}
>    \lambda &= 3.5,\\
>    P(\text{no bug}) &= e^{-3.5} \approx 0.030 .
>    \end{aligned}
>    $$
>
> 3. The software part became about 665 times more likely to be bug-free. The AES engine itself joined the TCB: its RTL must be correct, and it now leaks or resists power analysis on its own terms. The trade is usually worth making, because hardware engines are small and can be verified.

<Quiz id="q4" />

## Writing the security property {#property}

The property is the claim. "The PIN is protected" cannot be tested; a precise property names the observer, the action and the outcome. Properties come in two kinds.

- **Functional** (architectural) properties speak about values in architectural state: what loads return, which instructions trap, which writes take effect. For the lock: "every load, store or instruction fetch issued in U-mode to an address outside region R raises an access fault and changes no memory". It can be checked against the instruction-set specification, by tests or by formal proof.
- **Non-functional** (leakage) properties speak about what an observer learns from side effects: time, power, electromagnetic emanation. They need an **observation model** that says what the observer sees. For the lock: "for any two PINs and any guess, the check takes the same number of cycles". Physical leakage is usually stated quantitatively, for example "an attacker who records at most 100,000 power traces of the radio handshake recovers the key with probability at most 1%", and evaluated statistically.

A PIN check can satisfy its functional property perfectly and fail its leakage property. The program below models the check on a simulated core where setup costs 20 cycles and each digit compared costs 4 cycles. The early-exit version stops at the first wrong digit; the constant-time version always compares all four digits. The attacker tries each value of one digit, keeps the slowest, and moves to the next.

```python title="pin_timing.py"
# Toy PIN check on a simulated core: 20 cycles of setup, 4 per digit compared.
SECRET = [4, 2, 7, 1]

def early_exit(guess):
    for i, (g, s) in enumerate(zip(guess, SECRET)):
        if g != s:
            return False, 20 + 4 * (i + 1)
    return True, 20 + 4 * len(SECRET)

def constant_time(guess):
    diff = sum(g ^ s for g, s in zip(guess, SECRET))   # always all four digits
    return diff == 0, 20 + 4 * len(SECRET)

def attack(check):
    known = []
    for pos in range(4):
        times = []
        for d in range(10):
            ok, t = check(known + [d] + [0] * (3 - pos))
            if ok:
                return f"found {known + [d]} after {10 * pos + d + 1} guesses"
            times.append(t)
        print(f"  digit {pos}, cycles for guesses 0-9:", *times)
        known.append(times.index(max(times)))    # the slowest guess was right
    return "no PIN found after 40 guesses"

for check in (early_exit, constant_time):
    print(check.__name__)
    print(" ", attack(check))
```

```text output-of="pin_timing"
early_exit
  digit 0, cycles for guesses 0-9: 24 24 24 24 28 24 24 24 24 24
  digit 1, cycles for guesses 0-9: 28 28 32 28 28 28 28 28 28 28
  digit 2, cycles for guesses 0-9: 32 32 32 32 32 32 32 36 32 32
  found [4, 2, 7, 1] after 32 guesses
constant_time
  digit 0, cycles for guesses 0-9: 36 36 36 36 36 36 36 36 36 36
  digit 1, cycles for guesses 0-9: 36 36 36 36 36 36 36 36 36 36
  digit 2, cycles for guesses 0-9: 36 36 36 36 36 36 36 36 36 36
  digit 3, cycles for guesses 0-9: 36 36 36 36 36 36 36 36 36 36
  no PIN found after 40 guesses
```

With the early exit, the right first digit takes 28 cycles and every wrong one 24, so the attacker learns the PIN one digit at a time. Guessing blindly needs up to $10^4 = 10000$ guesses, or 5000.5 on average if the PIN is uniformly random. The leak cuts this to at most $4 \times 10 = 40$, and this PIN fell after 32. In the constant-time version every guess takes 36 cycles, so the timing carries no information.

The property is only as good as its observation model: here it counts cycles of a model, while on a real core a multiply or a load can itself take data-dependent time ([timing as a signal](/timing-as-a-signal-and-cycle-counters), [constant-time programming](/constant-time-programming)). A real lock also limits wrong attempts; the property should name that limit, and the design must decrease the attempt counter before it compares, so that cutting the power at a wrong guess cannot erase the failure.

> [!DEEPER] Going deeper: properties of one run and of two runs
>
> The functional property is a property of single executions: each run either has a U-mode access outside R that succeeds or it does not, and one bad run is a counterexample. The leakage property compares two executions that differ only in the secret and asks whether the observations are equal. This is **noninterference**, and Clarkson and Schneider (Journal of Computer Security, 2010) called such statements **hyperproperties**, because they are properties of sets of runs. The difference has practical weight. A testbench that runs the design once per input can find a functional bug, but a leakage property needs pairs of runs with different secrets, or, for noisy physical measurements, a statistical test over many runs, such as [Welch's t-test](/testing-for-timing-leaks-welch-and-dudect).

<Quiz id="q5" />

## STRIDE for a microcontroller {#stride}

A blank page is a poor way to find threats. STRIDE is a checklist from Microsoft, introduced by Loren Kohnfelder and Praerit Garg in 1999 and described at length in Adam Shostack's book *Threat Modeling: Designing for Security* (Wiley, 2014). Each letter names a threat that breaks one property: **Spoofing** breaks authenticity, **Tampering** integrity, **Repudiation** accountability, **Information disclosure** confidentiality, **Denial of service** availability, and **Elevation of privilege** authorisation.

Draw the system's elements and the data flowing between them, then ask the six questions of each element. For hardware the elements are the [initiators](/soc-anatomy-for-security#initiators) (cores, DMA engines, the debug module), the targets (flash, SRAM, fuses, peripherals), the interconnect, and the external interfaces (radio, keypad, debug pads, power pins). The table gives one example per letter for the lock.

| Threat | Example on the lock | Property broken | Defence |
|---|---|---|---|
| Spoofing | a cloned phone app sends "open" | authenticity | challenge-response with the shared key |
| Tampering | new firmware written through the debug port | integrity | secure boot from ROM, debug locked in production |
| Repudiation | nobody can tell which phone opened the door | accountability | signed log in a region only M-mode can write |
| Information disclosure | PIN learned from the check's timing or power | confidentiality | constant-time compare, power countermeasures |
| Denial of service | radio flooding, or wrong PINs that trigger lockout | availability | rate limits, a watchdog, a mechanical key |
| Elevation of privilege | a radio-stack bug in U-mode reaches M-mode | authorisation | PMP isolation, a small M-mode, Smepmp |

STRIDE finds threats but does not say who can carry them out or how likely they are, so each row still needs a rung of the ladder: power traces need a physical, non-invasive attacker, while the elevation row needs only a malformed radio packet. The defences apply the [principle of least privilege](/protection-and-the-access-matrix) through [protection domains](/protection-and-the-access-matrix): each part of the firmware gets only the memory it needs.

## Attack trees {#attack-trees}

An **attack tree** shows how threats combine into a goal and which path is cheapest; Bruce Schneier popularised the notation in 1999 (Dr. Dobb's Journal). The root is the attacker's goal. An **OR** node is reached when any child is, an **AND** node only when all children are. The leaves are basic steps labelled with the analyst's estimates, such as a cost and a probability of success. With costs in days and independent probabilities, values propagate upward:

- an AND node costs the sum of its children and succeeds with the product of their probabilities;
- an OR node reports two separate numbers: the cost of its cheapest child that can succeed, the path an attacker tries first, and the probability $1 - \prod_i (1 - p_i)$ that at least one child succeeds if the attacker tries them all, which costs the sum of their costs.

```python title="attack_tree.py"
# Attack tree for "learn the lock's PIN". A leaf holds (probability, cost in days).
from math import prod

def evaluate(node):
    kind, name, *rest = node
    if kind == "LEAF":
        return rest
    vals = [evaluate(child) for child in rest[0]]
    ps = [p for p, _ in vals]
    if kind == "AND":
        p, cost = prod(ps), sum(c for _, c in vals)
    else:
        p, cost = 1 - prod(1 - x for x in ps), min(c for x, c in vals if x > 0)
    print(f"  {kind} {name}: p = {p:.3f}, cost {cost} days")
    return p, cost

def tree(p_debug):
    return ("OR", "learn the PIN", [
        ("AND", "timing attack", [("LEAF", "send guesses by radio", 0.9, 1),
                                  ("LEAF", "resolve 4 cycles", 0.1, 10)]),
        ("AND", "read flash over debug", [("LEAF", "reach debug pads", 0.8, 2),
                                          ("LEAF", "debug left enabled", p_debug, 1)]),
        ("AND", "software exploit", [("LEAF", "bug in radio stack", 0.3, 20),
                                     ("LEAF", "escalate U to M", 0.1, 30)])])

for p_debug in (0.2, 0.0):
    print(f"debug left enabled with probability {p_debug}")
    evaluate(tree(p_debug))
```

```text output-of="attack_tree"
debug left enabled with probability 0.2
  AND timing attack: p = 0.090, cost 11 days
  AND read flash over debug: p = 0.160, cost 3 days
  AND software exploit: p = 0.030, cost 50 days
  OR learn the PIN: p = 0.259, cost 3 days
debug left enabled with probability 0.0
  AND timing attack: p = 0.090, cost 11 days
  AND read flash over debug: p = 0.000, cost 3 days
  AND software exploit: p = 0.030, cost 50 days
  OR learn the PIN: p = 0.117, cost 11 days
```

![An attack tree drawn from left to right. The root, an OR node, is learn the PIN, with probability 0.259 for an attacker who tries every path and cheapest cost 3 days. Its three AND children are: timing attack, probability 0.090 and 11 days, which needs send guesses by radio (0.9, 1 day) and resolve 4 cycles (0.1, 10 days); read flash over the debug port, probability 0.160 and 3 days, which needs reach debug pads (0.8, 2 days) and debug left enabled (0.2, 1 day); and software exploit, probability 0.030 and 50 days, which needs bug in radio stack (0.3, 20 days) and escalate U to M (0.1, 30 days).](figures/attack-tree.svg)

*Figure 4. The attack tree for learning the PIN, with the values the program computes. The cheapest path is the debug port.*

The cheapest path in Figure 4 reads the PIN out of flash through a debug port left enabled: 3 days. Locking the debug port sets that leaf to 0, and the second run shows the effect: the chance for an attacker who tries every path falls from 0.259 to 0.117, and the cheapest path becomes the timing attack, at 11 days, which the constant-time check would remove too.

The leaf values are estimates, and the steps are often dependent (an attacker who opens the case for the debug pads can also measure power), so the tree organises judgment without replacing it. What it shows reliably is the structure: which defence cuts the most paths.

<Quiz id="q6" />

## What PMP promises, exactly {#pmp}

RISC-V physical memory protection (PMP), on which the lock and many RISC-V enclaves depend, is a good case for reading a hardware guarantee exactly. The encoding is covered in [RISC-V PMP](/riscv-pmp); the specification promises the following.

- **Which accesses are checked.** All accesses whose effective privilege is S or U: instruction fetches, loads and stores. Page-table walks are checked as S-mode accesses. M-mode loads and stores are checked when the MPRV bit is set and MPP holds S or U, so firmware copying data for a U-mode task obeys the task's limits. Other M-mode accesses are checked only against entries whose lock bit L is set; L also makes the entry unchangeable until reset.
- **Which entry decides.** The lowest-numbered entry that matches any byte of the access decides, and it must match all bytes, or the access fails.
- **No match.** An M-mode access succeeds. An S- or U-mode access fails if at least one entry is implemented.
- **Failure.** A failed access raises an instruction, load or store access fault, taken precisely at the processor.

Take entry 0 covering the 4 KiB buffer from `0x2000_0000` to `0x2000_0FFF` with R and W set and X clear, L clear except in row 7, and no other entry. Each numbered row of the table tests one clause.

| Access | Result |
|---|---|
| **1.** U load at `0x2000_0800` | allowed: R is set |
| **2.** U fetch at `0x2000_0800` | access fault: X is clear |
| **3.** U 4-byte store at `0x2000_1000` | access fault: no entry matches |
| **4.** U 8-byte store at `0x2000_0FFC` | access fault if done as one access: the entry matches only the first 4 bytes |
| **5.** M store at `0x2000_1000` | allowed: no match, and M succeeds |
| **6.** M fetch at `0x2000_0800` | allowed: L is clear, so M ignores R, W and X |
| **7.** M fetch at `0x2000_0800`, L = 1 | access fault: with L set, X clear binds M too |

The store in row 4 is misaligned (`0x2000_0FFC` is not a multiple of 8), and its result assumes the core performs it as one access. A core may instead raise a misaligned exception, or split the store into parts checked separately; a part that passes may then become visible even though another part faults. Stores wider than the register width, such as an 8-byte floating-point store on a 32-bit core, may be split in the same way.

What the specification does not promise matters as much.

- **Other initiators.** PMP is a check inside each hart. A DMA engine, a debug module with its own path to the bus, and an accelerator reach memory without passing through it (Figure 5). Protecting memory from them needs an [IOPMP](/iopmp-protection-for-bus-initiators), [World IDs](/worldguard-and-world-ids) or [a check at the target](/soc-anatomy-for-security#who-checks).
- **M-mode.** With L clear, M-mode ignores every entry, so all M-mode firmware is in the TCB of every PMP-based isolation. [Smepmp](/smepmp-machine-mode-lockdown) narrows what M-mode may do.
- **The configuration.** PMP faithfully enforces whatever M-mode wrote, including a wrong address.
- **Timing.** Nothing is said about how long accesses take, so one domain's allowed accesses can be observed by another through timing.
- **Addresses and storage.** PMP protects physical addresses. If two addresses reach the same DRAM cell, protecting one leaves the other open.
- **Faults.** A glitch that flips a configuration bit changes the policy without any privileged write, a topic for [faults against PMP](/faults-against-pmp-and-isolation).

![A hart on the left holds two sources of accesses. U-mode or S-mode accesses pass through the PMP and reach the bus only if an entry allows them. M-mode accesses skip the PMP unless the matching entry is locked. On the right, a DMA engine and a debug module reach the bus directly, labelled not seen by PMP. The bus connects to flash, SRAM with the protected region R, and peripherals.](figures/pmp-coverage.svg)

*Figure 5. Which accesses PMP checks. Only accesses that start in the hart pass through it, and M-mode accesses only for locked entries.*

<Quiz id="q7" />

## Three published scopes {#papers}

Papers state their threat models in a few paragraphs, and the details decide what the results mean. The three below attack isolation through timing, attack it through memory layout, and state no attacker at all.

**BUSted.** In 2024, Rodrigues, Oliveira and Pinto showed that the bus of a microcontroller leaks timing between isolated domains (IEEE S&P). Their attacker controls one isolated domain, such as the [non-secure world](/soc-anatomy-for-security#amba) of an Arm TrustZone-M microcontroller, with its timer and DMA engine, and knows the victim's code, which branches on a secret. The trusted kernel is assumed correct and in the TCB, secure boot starts a known state, and physical attacks are out of scope. The mechanism is bus arbitration: when the CPU and the DMA engine access the same memory bank in the same cycle, one of them waits. The spy's DMA engine keeps reading the bank, and a slow transfer reveals when the victim touched it, and so which side of a branch it took, even when both sides take equally long. The authors report the channel on 11 microcontrollers from five instruction-set architectures and five manufacturers, and recovered a 4-digit PIN from a keypad application on two TrustZone-M boards running Trusted Firmware-M. No access crossed a boundary: the attack breaks a leakage property that no memory-protection unit promises, and the defences remove secret-dependent memory accesses or keep the untrusted domain off the victim's memory bank ([bus contention](/bus-contention-and-dma-timing-channels)).

**Physical Memory Please.** In 2026, Louka, De Meulemeester, Keuchel, Verbauwhede and Van Bulck showed that memory aliasing defeats PMP-based enclaves (Microarchitecture Security Conference). All software outside the enclave and the security monitor is malicious, including the S-mode Linux kernel, and all M-mode code (OpenSBI, the Keystone monitor, the zero-stage boot loader) is trusted and bug-free. The board has removable memory modules, and the attacker can do at least one of three things: rewrite a module's configuration chip, which many modules leave writable; control the firmware that configures the memory controller; or touch the module once. Memory is not encrypted. By making the memory controller believe the module is larger, they make two physical addresses reach the same DRAM cell. PMP protects one of the two names, and the malicious kernel hands the enclave memory whose alias it keeps. The authors report full read and write access to enclave memory and the extraction of a platform key from M-mode memory that let them forge Keystone's attestation reports. Their defence checks for aliases at boot. PMP's promise had silently assumed "each physical address names its own storage", an assumption that belonged in the trusted base.

**RISC-V needs secure "wheels".** In 2024, Pinto and co-authors examined isolation for automotive microcontrollers in an arXiv paper. It states no attacker model: it cites the automotive security standard ISO 21434 but argues mainly from freedom from interference, so that low-criticality software cannot disturb high-criticality software on the same chip. The scope is the [**initiator side**](/soc-anatomy-for-security#who-checks), the identities and checks attached to the harts and other agents that start bus transactions. Checks at the memories and peripherals are deferred to future work, only microcontrollers without an MMU are considered, and M-mode firmware is trusted at the highest integrity. Within that scope the paper argues that WorldGuard's limit of 32 worlds is too small for large automotive controllers, and proposes extensions with up to 128.

BUSted gives the attacker a DMA engine explicitly. Under Pinto's scope, "a low-criticality task cannot overwrite a high-criticality partition through a DMA channel it owns" depends on target-side checks the paper leaves out; it supports "each initiator can carry the right world identity", and reading it as resistance to a DMA attacker is a category error.

<Quiz id="q8" />

## Gaps and exclusions {#gaps}

The same gaps recur across published threat models.

- **Physical access left unstated.** A model that never mentions physical access makes no claim about it; ask whether the device sits in a locked data centre or in an attacker's hands.
- **Constant-time code assumed.** BUSted shows what follows when the victim has secret-dependent timing.
- **No DMA or other initiators.** Core-side checks are evaluated as if the core were the only initiator.
- **A fixed memory map.** The map from addresses to cells may be under the attacker's influence.
- **Trusted firmware treated as proven.** "All M-mode code is trusted" is a large assumption for many thousands of lines.

Out of scope means the result says nothing about an attack, which differs from saying the attack fails. A model excludes an attack because the product's attackers lack that capability, another layer handles it, or resisting it costs too much. The lock may exclude invasive attacks, since a burglar with a laboratory would rather break the door; a payment card cannot, because its attackers have time, equipment and money to gain. An evaluation that tests an attack outside the stated model, such as glitching a design that assumed trusted hardware, probes the model's boundary and says nothing about whether the design met its own claims.

For any paper, answer five questions: who is trusted, what the attacker controls, whether physical access is granted, which properties are claimed, and what is excluded. The [chapter on threat modelling in practice](/hardware-threat-modelling-in-practice) turns such answers into experiments, and the next chapter, on [hardware vulnerability classes](/hardware-vulnerability-classes-and-cwe), catalogues the bugs that sit inside TCBs.

## A last exercise: the smart card {#exercise}

A common interview question: write the threat model for a payment smart card that signs transactions with a private key held on the card and protects them with a PIN.

> [!SOLUTION] Show solution
>
> 1. **Assets.** The private signing key, the PIN, the PIN retry counter, and the transaction counter that stops replays.
> 2. **Adversary goals.** Extract the key (confidentiality), sign without the PIN or bypass the retry limit (integrity of authorisation), clone the card (authenticity), replay an old transaction (freshness).
> 3. **Capabilities.** Possession of the card for days or weeks; a malicious terminal that sees and changes every message on the card interface, a Dolev-Yao attacker on that link; power and electromagnetic measurement; clock, voltage and laser fault injection; and, for high-assurance products, invasive work with a laboratory budget.
> 4. **Trust assumptions.** The card's chip, its ROM and card operating system, and the personalisation step in which the issuer generates or loads the key. The issuer's back end is trusted.
> 5. **Security property.** The key cannot be recovered with fewer than a stated number of traces or fault attempts, with that number set by the evaluation, and no more than the allowed number of wrong PINs is accepted, even if power is cut at any moment.
> 6. **Out of scope.** A malicious issuer, compromise of the personalisation facility, and attacks on the bank's systems.
>
> An interviewer usually follows up with the retry counter: the card must decrease it in non-volatile memory before it compares the PIN, and restore it after a correct PIN, so that removing the card from the reader as soon as a wrong guess is detected cannot reset the count.

## Sources {#sources}

- Dolev and Yao, "On the Security of Public Key Protocols", IEEE Transactions on Information Theory, 1983.
- CNSSI 4009, Committee on National Security Systems Glossary, as reproduced in the NIST glossary entry "trusted computing base".
- Shostack, *Threat Modeling: Designing for Security*, Wiley, 2014.
- Schneier, "Attack Trees", Dr. Dobb's Journal, 1999.
- Szefer, *Principles of Secure Processor Architecture Design*, Morgan & Claypool, 2018.
- The RISC-V Instruction Set Manual, Volume II: Privileged Architecture, the section on physical memory protection.
- Klein et al., "seL4: Formal Verification of an OS Kernel", SOSP 2009.
- Steinberg and Kauer, "NOVA: A Microhypervisor-Based Secure Virtualization Architecture", EuroSys 2010.
- Checkoway and Shacham, "Iago Attacks", ASPLOS 2013.
- Clarkson and Schneider, "Hyperproperties", Journal of Computer Security, 2010.
- Murdock et al., "Plundervolt", IEEE S&P 2020.
- Buhren, Jacob, Krachenfels and Seifert, "One Glitch to Rule Them All", ACM CCS 2021.
- Amar et al., "CHERIoT RTOS", SOSP 2025.
- Boubakri and Zouari, "A Survey of RISC-V Secure Enclaves and Trusted Execution Environments", Electronics, 2025.
- Rodrigues, Oliveira and Pinto, "BUSted!!!", IEEE S&P 2024.
- Louka et al., "Physical Memory Please", Microarchitecture Security Conference 2026.
- Pinto et al., "RISC-V Needs Secure 'Wheels'", arXiv preprint, 2024.
