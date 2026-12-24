---
title: "Bus Contention Channels on Microcontrollers: BUSted and the DMA as a Timer"
slug: "bus-contention-and-dma-timing-channels"
date: "2026-12-24"
updated: "2026-12-24"
description: "When a processor and a DMA engine want the same memory bank in the same cycle, one of them waits, and a spy that times its own DMA transfers learns when the victim touched the bank. This chapter builds the BUSted attack on a cycle model of a bus arbiter, re-derives its keypad PIN example and tests the defences, including time-division arbitration."
tags: [hardware-security, side-channels, bus-contention, dma, microcontrollers, trustzone-m, busted, arbitration]
series: "hardware-security"
series_order: 103
teaches: [hws-bus-arbitration-leak, hws-busted-mechanism, hws-bus-channel-defences]
mentions: [hws-initiator-and-target, centralized-vs-distributed-arbitration]
prerequisites: [lab-interrupt-latency-on-picorv32, arbitration-and-interrupts]
merged_from: []
---

The interrupt attacks of this part need a victim that can be interrupted. A victim that [switches interrupts off](/single-stepping-enclaves-and-mcus#defences) while it handles a secret defeats them, and BUSted showed that this is not enough. Rodrigues, Oliveira and Pinto (IEEE Symposium on Security and Privacy, 2024) started from the observation that the processor is not the only part of a microcontroller that uses memory. A DMA engine copies data on its own, and when it and the processor ask for the same memory bank in the same cycle, the bus makes one of them wait. A spy that owns the DMA engine and a timer can measure that wait, learn the cycle in which the victim used the bank, and from that cycle learn which side of a branch the victim took. The authors read a four-digit PIN out of the secure world of two Arm TrustZone-M microcontrollers this way, with every memory-protection rule configured correctly.

This chapter builds the attack on a cycle model of one memory bank, a processor and a DMA engine, written in Python: the arbiter, BUSted's toy victim, the template the spy profiles, the hardware gadgets that let a spy watch a victim it cannot interrupt, and the keypad PIN. It then tests the defences on the same model, among them time-division arbitration, which removes the channel. Every experiment is simulated.

**Prerequisites:** the arbitration policies of [arbitration and interrupts](/arbitration-and-interrupts#fixed-vs-round-robin); [initiators, targets and DMA](/soc-anatomy-for-security#initiators) on a chip; [TrustZone-M](/trustzone-m); the interrupt channels of the previous chapters ([interrupt latency](/interrupt-latency-side-channels), [single-stepping](/single-stepping-enclaves-and-mcus) and [the lab](/lab-interrupt-latency-on-picorv32)), for comparison.

## The bus as shared state {#shared-state}

Inside a microcontroller, the processor, the memories and the peripherals meet at a central interconnect, the bus matrix. A block that starts a transfer is an initiator and a block that answers is a target ([initiators and targets](/soc-anatomy-for-security#initiators) introduces both; BUSted's paper says bus main and secondary). Transfers to different targets proceed in parallel at full speed. When two initiators address the same target in the same cycle, the target's arbiter picks one, and the other waits. The authors found two policies in the microcontrollers they surveyed: fixed priority, where the higher-ranked initiator always wins, and round robin, where the initiators take turns. Both are worked through in [the computer-organisation series](/arbitration-and-interrupts#fixed-vs-round-robin), together with centralised and [distributed arbitration](/arbitration-and-interrupts#distributed).

The processor is rarely the only initiator. A DMA engine copies memory without the processor, so it is wired to the matrix as an initiator, and so are Ethernet, USB and SD controllers with their own DMA and a second core where there is one. An SRAM bank has one port and serves one access at a time.

Memory protection decides whether an access may happen. An MPU, a PMP or the attribution units of TrustZone-M can give the victim one region of a bank and the spy another, and every check passes. The port in front of the bank is still shared, and the time an access takes depends on who else wanted the port in that cycle.

![A block diagram. Top: the CPU, time-shared between spy and victim, and a DMA engine owned by the spy. Both connect down to a wide bar labelled bus matrix with an arbiter, priority or round robin. Below the matrix: SRAM bank 1, split by a dashed line marked MPU or PMP boundary into victim data and spy data, with arrows from both initiators converging on its single port; a timer; and SRAM bank 2. A note beside bank 1 says both want the port in cycle t, so one waits.](figures/bus-setting.svg)

*Figure 1. BUSted's setting. Protection splits bank 1 by address, and every check passes, but the bank's single port is shared by both initiators.*

Microarchitectural channels come in two kinds. A **persistent-state** channel changes a structure that keeps its state, such as a cache line or a predictor entry, and the spy reads it later. A **transient-state** channel, also called stateless or contention-based, exists only while two parties compete for a resource of limited bandwidth, and it leaves no trace afterwards. The bus channel is of the second kind: once a transfer has finished, nothing records that it had to wait, so the spy must observe the contention in the cycle it happens.

**The attacker and the victim.** In BUSted's threat model the attacker controls one isolated domain, for example the non-secure world of a TrustZone-M microcontroller, with its timers and its DMA engine, and wants a secret held by another domain. The victim runs on request from the attacker, and its code, which the attacker knows, contains control flow that depends on the secret. The trusted kernel and secure boot are correct, and physical attacks such as fault injection are out of scope. The victim disables interrupts while it runs, the standard answer to [interrupt-latency attacks](/interrupt-latency-side-channels#boundary), so the spy cannot stop it to look. The processor is time-shared between spy and victim; the DMA engine belongs to the spy and reads and writes only the spy's own memory.

<Quiz id="q1" />

## How contention becomes a delay {#contention}

BUSted's paper explains the delay with a round-robin bus whose quantum, the number of cycles an initiator keeps the bank once it wins, is 2 cycles. The spy's DMA engine performs a probe: it reads a word from the shared bank and writes it to the control register of a timer on another port, which stops the timer. Without contention the read takes one quantum and the write takes 2 more cycles, so the probe takes 4 cycles. If the processor wins the bank in the cycle the probe asks for it, the read waits one quantum and the probe takes 6 cycles. A probe that arrives one cycle after the processor has won waits only for the rest of that quantum, 1 cycle, and takes 5.

![Two timing diagrams on a cycle axis from 0 to 7. Top, no contention: the DMA reads the bank in cycles 0 and 1 and writes the timer register in cycles 2 and 3; a bracket reads latency 4. Bottom, contention: the CPU's store holds the bank in cycles 0 and 1, the DMA's read waits, runs in cycles 2 and 3, and the write follows in cycles 4 and 5; a bracket reads latency 6, with the 2 waiting cycles marked.](figures/contention.svg)

*Figure 2. One probe with and without contention, quantum 2. When the CPU wins the tie, the DMA's read waits one quantum and the spy's timer reads 6 instead of 4.*

The model makes these rules exact. A winner keeps the bank for one quantum and cannot be cut short; the arbiter decides in every cycle in which the bank is free; and a processor that waits stalls, so its later accesses move back by the same number of cycles. Under round robin, a tie goes to the initiator that was not served last. Fixed priority (`"cpu-first"`, `"dma-first"`) and time-division multiplexing (`"tdm"`, used in the [section on defences](#defences)) are the other policies:

```python id="model-arbiter"
def arbitrate(cpu, dma, policy, last="dma"):
    """Grant cycle of every request. policy: "rr" (round robin: on a tie the initiator not served last wins),
    "cpu-first" or "dma-first" (fixed priority), "tdm" (each initiator owns alternate slots of Q cycles)."""
    want, got, free, t = {"cpu": list(cpu), "dma": list(dma)}, {"cpu": [], "dma": []}, 0, 0
    while want["cpu"] or want["dma"]:
        ready = [m for m in ("cpu", "dma") if want[m] and want[m][0] <= t]
        if policy == "tdm":
            ready = [m for m in ready if m == ("cpu", "dma")[t // Q % 2] and t % Q == 0]
        if t >= free and ready:
            if len(ready) == 1:
                win = ready[0]
            elif policy == "rr":
                win = "cpu" if last == "dma" else "dma"
            else:
                win = policy.split("-")[0]
            wait = t - want[win].pop(0)
            got[win].append(t)
            free, last = t + Q, win
            if win == "cpu":             # a stalled CPU pushes its later accesses back
                want["cpu"] = [r + wait for r in want["cpu"]]
        t += 1
    return got
```

A probe issued in cycle $p$ and granted in cycle $g$ takes

$$
L = (g - p) + Q + W
$$

cycles, where $Q = 2$ is the quantum of the read and $W = 2$ the cycles of the write to the timer register. The wait $g - p$ is 0 when the bank is free, so the uncontended latency is $L = 4$, and the spy's question is whether a probe took longer than 4 cycles.

Contention always delays someone. When the DMA engine is granted first, the processor waits and the victim runs slightly slower. BUSted measures the delay on the spy's side, where the spy owns the timer.

<Quiz id="q2" />

## A balanced branch seen from the bus {#toy}

BUSted's toy victim is an if-else statement on a secret bit $s$, compiled for an Arm Cortex-M33 without optimisation:

- If path ($s = 1$): `cmp` (1 cycle), `beq` not taken (1), `movs` (1), `str` (1), `b` (2), `nop` (1).
- Else path ($s = 0$): `cmp` (1), `beq` taken (3), `movs` (1), `str` (1), `nop` (1).

The paths take $1 + 1 + 1 + 1 + 2 + 1 = 7$ and $1 + 3 + 1 + 1 + 1 = 7$ cycles, and the code fits in one 16-byte line of the instruction cache, so a timer around the call and the instruction cache both see the same thing for either secret. The only data access is the store `str`. Counting the `cmp` as cycle 0, it happens in cycle 3 on the if path and in cycle 5 on the else path: the taken branch costs 2 cycles more than the untaken one, and the 2-cycle `b` on the if path pays them back after the store, the same balancing as in the [loop of the Nemesis chapter](/interrupt-latency-side-channels#reconstruct).

![Two rows of cycle boxes numbered 0 to 6. The if path: cmp, beq, movs, str in cycle 3 (shaded), a two-cycle b, nop. The else path: cmp, a three-cycle beq in cycles 1 to 3, movs, str in cycle 5 (shaded), nop. Below, the pruned template as a small table: probe cycle 3 gives 6 for s = 1 and 4 for s = 0; cycle 4 gives 5 and 4; cycle 5 gives 4 and 6; cycle 6 gives 4 and 5.](figures/toy-template.svg)

*Figure 3. The toy victim and its pruned template in the model. Both paths take 7 cycles; the store, and with it the contention, moves by 2 cycles.*

BUSted turns this into a **template attack**: first learn what each secret looks like through the channel, then match a live observation against it, as [M-Step](/single-stepping-enclaves-and-mcus#m-step) did with latency traces.

**Profiling.** The spy runs the victim with each secret it wants to recognise, in an environment it controls, and creates contention in one chosen cycle per run, as the paper does. A probe answers only for the cycle in which it was issued, because the bus keeps no record, and each probe holds the bank for a quantum and can stall the victim, so probes packed closely together would change the timing they measure. Probes spaced far apart, like the one-per-iteration probes of the keypad attack, can share a run. Repeating the run for every cycle gives the **raw template**, with one row per victim cycle and one column per execution path. Rows that are equal in every column carry no information and are removed, which leaves the **pruned template**. To tell $N$ paths apart, the pruned template needs at least $N$ distinct entries. The program below profiles the model, probing each of cycles 0 to 7 for both secrets, and then plays the attack with a single probe in cycle 3:

```python title="toy.py"
"""Profiling BUSted's toy victim: one DMA probe per run, in every cycle, for both secrets."""
from busmodel import IF_PATH, ELSE_PATH, bank_cycles, probe

paths = {"s=1": bank_cycles(IF_PATH), "s=0": bank_cycles(ELSE_PATH)}
print("store cycle:", {s: c[0] for s, c in paths.items()})
raw = {s: [probe(c, p) for p in range(8)] for s, c in paths.items()}
for s, row in raw.items():
    print(f"raw template {s}, probe in cycle 0-7: {row}")
kept = [p for p in range(8) if raw["s=1"][p] != raw["s=0"][p]]
print("pruned template:", {p: (raw["s=1"][p], raw["s=0"][p]) for p in kept})
for s, c in paths.items():                # exploitation: one probe in cycle 3
    lat = probe(c, 3)
    print(f"victim with {s}: probe in cycle 3 takes {lat} -> guess {'s=1' if lat > 4 else 's=0'}")
```

```text id="toy-out"
store cycle: {'s=1': 3, 's=0': 5}
raw template s=1, probe in cycle 0-7: [4, 4, 4, 6, 5, 4, 4, 4]
raw template s=0, probe in cycle 0-7: [4, 4, 4, 4, 4, 6, 5, 4]
pruned template: {3: (6, 4), 4: (5, 4), 5: (4, 6), 6: (4, 5)}
victim with s=1: probe in cycle 3 takes 6 -> guess s=1
victim with s=0: probe in cycle 3 takes 4 -> guess s=0
```

<details><summary>Full program</summary>

```python title="busmodel.py"
"""One SRAM bank shared by a CPU and a DMA engine, cycle by cycle.

Model assumptions: the bank has one port; a granted request keeps it for one bus quantum of Q = 2 cycles and cannot
be cut short; the arbiter decides in every cycle in which the bank is free; a CPU that waits stalls, so its later
accesses move back by the same number of cycles; a DMA probe reads the bank and then spends W = 2 cycles writing a
timer register on another port, which never contends. Nothing is random.
"""
Q, W = 2, 2                              # bus quantum; the DMA's write to the timer register

# BUSted's toy victim (Cortex-M33, -O0): instruction and cycles; the str is the only data-bank access.
IF_PATH = [("cmp", 1), ("beq", 1), ("movs", 1), ("str", 1), ("b", 2), ("nop", 1)]       # s = 1
ELSE_PATH = [("cmp", 1), ("beq", 3), ("movs", 1), ("str", 1), ("nop", 1)]               # s = 0


def bank_cycles(path, start=0):
    """Cycles in which the path asks for the data bank."""
    out, t = [], start
    for op, n in path:
        if op in ("ldr", "str"):
            out.append(t)
        t += n
    return out


def arbitrate(cpu, dma, policy, last="dma"):
    """Grant cycle of every request. policy: "rr" (round robin: on a tie the initiator not served last wins),
    "cpu-first" or "dma-first" (fixed priority), "tdm" (each initiator owns alternate slots of Q cycles)."""
    want, got, free, t = {"cpu": list(cpu), "dma": list(dma)}, {"cpu": [], "dma": []}, 0, 0
    while want["cpu"] or want["dma"]:
        ready = [m for m in ("cpu", "dma") if want[m] and want[m][0] <= t]
        if policy == "tdm":
            ready = [m for m in ready if m == ("cpu", "dma")[t // Q % 2] and t % Q == 0]
        if t >= free and ready:
            if len(ready) == 1:
                win = ready[0]
            elif policy == "rr":
                win = "cpu" if last == "dma" else "dma"
            else:
                win = policy.split("-")[0]
            wait = t - want[win].pop(0)
            got[win].append(t)
            free, last = t + Q, win
            if win == "cpu":             # a stalled CPU pushes its later accesses back
                want["cpu"] = [r + wait for r in want["cpu"]]
        t += 1
    return got


def probe(cpu, p, policy="rr", last="dma"):
    """Latency the spy measures for one DMA probe issued in cycle p."""
    return arbitrate(cpu, [p], policy, last)["dma"][0] - p + Q + W


def run_time(path, policy="rr"):
    """Cycles the victim needs with no DMA traffic: its length plus every cycle it stalls."""
    length, reqs = sum(n for _, n in path), bank_cycles(path)
    got = arbitrate(reqs, [], policy)["cpu"]
    return length + (got[-1] - reqs[-1] if reqs else 0)
```

</details>

The store's cycle shows up where the rules predict. A probe in cycle 3 meets the if path's store in the same cycle; at the start of a run the arbiter last served the DMA, so the processor wins the tie and the probe takes 6 cycles. A probe in cycle 4 arrives while the store holds the bank and takes 5. The else path gives the same pattern 2 cycles later. A probe in cycle 2 overlaps the if path's store too, but the DMA engine is granted first, so the victim's store waits 1 cycle and the probe takes the uncontended 4. Four rows survive pruning, and any one of them separates the two paths.

**Exploitation.** On the real victim, the spy probes one cycle from the pruned template and matches the result: in cycle 3, a latency of 6 means $s = 1$ and a latency of 4 means $s = 0$. One complication remains. The victim does not start at a fixed time after the spy's request, because the trusted firmware first switches worlds. BUSted calls the cycle in which the code of interest starts the **base cycle** $t_{\text{base}}$. The spy finds it by recording a trace of the whole call, firmware and victim, and searching it for the pattern of the raw template; it then probes the cycles $t_{\text{base}} + t_{\text{offset}}$ that the pruned template marks. The yes-or-no answers form a **contention vector**, which is compared with the rows of the **leakage matrix**, the part of the pruned template at the chosen offsets. A small microcontroller is deterministic, so a trace recorded once stays valid for later runs.

<Quiz id="q3" />

## Spying without a second core: hardware gadgets {#gadgets}

On a desktop processor the spy would be a thread on another core. BUSted's authors list four obstacles on a microcontroller:

1. The bus keeps no state, so contention must be caught in the cycle it happens.
2. There is usually one core, so spy code cannot run beside the victim.
3. The victim disables interrupts, so the spy cannot preempt it.
4. The secret, a PIN typed once, is used in one run, so the spy has one chance.

Their answer is to build the spy out of peripherals. A **hardware gadget** is a small group of memory-mapped peripherals, such as timers, DMA channels, DMA request multiplexers, event systems and configurable logic, programmed to act without the processor. Once the spy has set them up and called the victim, the gadgets run in parallel with it, synchronised to the cycle, because nothing on a small microcontroller makes the timing vary. Two elementary gadgets do the work.

- The **detect contention gadget** starts a timer and a DMA transfer together. The DMA engine reads the shared bank and writes the value to the timer's control register, which stops the timer. A compare register holds the threshold, the uncontended latency of 4 cycles in the paper's example; if the count passes it, the timer raises an event or interrupt for the spy's code or for another gadget. This is the model's probe, and it reports contention in one chosen cycle while the victim runs.
- The **record contention gadget** makes a DMA engine copy a free-running timer into memory on each trigger. After the victim returns, the gaps between the stored values replay the contention history. In the paper's example, two consecutive transfers store 1 and 5 without contention, a gap of 4 cycles, and 1 and 7 with it, a gap of 6. This gadget records many cycles per run and suits the profiling phase.

The paper calls the first form **read-stage contention**, because the DMA's read of the shared bank is delayed, and the second **write-stage contention**, because the DMA's write into the shared bank is. A **trigger gadget**, a timer that fires at a programmed cycle, starts the others at the right moment. Gadgets wired together through the peripherals' own trigger lines form a **smart gadget network**.

<Quiz id="q4" />

## Worked example: the keypad PIN {#keypad}

The victim is a smart-lock application built on a trusted-keypad reference design from Texas Instruments, the same application the [Nemesis attack](/interrupt-latency-side-channels#bsl) used, running as a trusted application in the secure world. Its `read_keypad` function scans a 4 by 4 keypad: a loop visits all 16 keys and stores a newly pressed key to `pin[]`, and any other key to `dummy_pin[]`. Its caller repeats the scan until four digits have arrived. The source is balanced, but in the compiled code the store happens in a different cycle of the iteration on the two paths. Profiling covers 17 paths, one per key and one for no key, and the spy then watches one cycle in each iteration: contention in that cycle of iteration $k$ means key $k$.

The paper illustrates the timing with assumed values: the loop starts at $t_{\text{base}} = 1000$, the chosen offset is 14 and an iteration takes 50 cycles, so key $k$ is checked in cycle

$$
c_k = 1000 + 14 + 50k, \qquad k = 0, 1, \ldots, 15.
$$

Key 0 is probed in cycle 1014, key 1 in cycle 1064 and key 15 in cycle 1764. A trigger gadget fires at each $c_k$, and a **counter gadget** counts the triggers. When the detect gadget reports contention, a read-secret gadget copies the counter, which holds the key's index: a counter of 7 means that seven probes passed quietly and the eighth, in cycle $1014 + 7 \cdot 50 = 1364$, met the store. An auto-sync gadget then realigns the network with the victim for the next probe.

The model re-derives the example with the same three numbers. It places the store to `pin[]` at offset 13 of an iteration and the store to `dummy_pin[]` at offset 17, keeps the loop's other variables in registers, and profiles iteration 1 with one probe per run. It then runs six scans while the user types 7, 3, 9 and 0, with no key pressed in the first and fourth scans:

```text id="keypad-out"
pruned template (offset: pressed, not pressed): {14: (5, 4), 18: (4, 5)}
offset 14: probe cycles c_k = 1014, 1064, ..., 1764
scan, key None: contention at counter values []
scan, key 7: contention at counter values [7]
scan, key 3: contention at counter values [3]
scan, key None: contention at counter values []
scan, key 9: contention at counter values [9]
scan, key 0: contention at counter values [0]
recovered PIN: [7, 3, 9, 0]
```

<details><summary>Full program</summary>

```python title="keypad.py"
"""The keypad PIN: profile one loop iteration, then one probe per iteration and a counter of probes."""
from busmodel import probe, arbitrate, Q, W

T_BASE, LOOP, KEYS = 1000, 50, 16        # the paper's illustrative start cycle and iteration length
PRESSED, IDLE = 13, 17                   # model: offset of the store to pin[] or to dummy_pin[]


def scan(key):
    """Data-bank accesses of one read_keypad call in which only `key` is newly pressed (None: no key)."""
    return [T_BASE + LOOP * k + (PRESSED if k == key else IDLE) for k in range(KEYS)]


# profiling: iteration 1 pressed or not (iteration 0 had no key), one probe per run
rows = {off: (probe(scan(1), T_BASE + LOOP + off), probe(scan(None), T_BASE + LOOP + off))
        for off in range(LOOP)}
print("pruned template (offset: pressed, not pressed):", {o: r for o, r in rows.items() if r[0] != r[1]})
OFF = min(o for o, r in rows.items() if r[0] > r[1])
probes = [T_BASE + OFF + LOOP * k for k in range(KEYS)]
print(f"offset {OFF}: probe cycles c_k = {probes[0]}, {probes[1]}, ..., {probes[-1]}")

pin = []
for key in (None, 7, 3, None, 9, 0):     # six scans while the user types 7, 3, 9, 0
    grants = arbitrate(scan(key), probes, "rr")["dma"]
    hits = [k for k, (g, c) in enumerate(zip(grants, probes)) if g - c + Q + W > 4]
    print(f"scan, key {key}: contention at counter values {hits}")
    pin += hits
print("recovered PIN:", pin)
```

</details>

Profiling picks offset 14, one cycle after the store, and the reason is the tie rule. Every iteration contains a store, so the processor was served last when a probe aimed at the store's own cycle arrives. Round robin then gives the bank to the DMA engine, the store waits, and the probe takes 4 cycles on both paths. A probe one cycle later finds the bank already held by the store and waits 1 cycle on the pressed path, whatever the tie rule. The spy does not need to know any of this, because profiling finds the offset. Each scan then yields the counter value of the pressed key, or nothing, and the four scans with a key give the PIN.

![A horizontal axis of victim cycles from 1000 to 1800 with 16 loop iterations of 50 cycles each, labelled key 0 to key 15. A probe tick sits 14 cycles into each iteration, at 1014, 1064 and so on to 1764. All ticks are grey except the one at 1364 in iteration 7, which is red and labelled contention. Below the axis, a counter row shows the values 0 to 15 under the ticks, and the value 7 under the red tick is circled: it names the pressed key.](figures/keypad.svg)

*Figure 4. One scan of the keypad with key 7 pressed. The detect gadget fires at the probe in cycle 1364, and the counter gadget's value names the key.*

**On the boards.** BUSted ran the attack on two Armv8-M boards with Trusted Firmware-M (TF-M), Arm's reference secure firmware, and recovered the PIN in every run on both:

| | ST NUCLEO-L552ZE-Q | Microchip ATSAML11E16A |
|---|---|---|
| Core, clock | Cortex-M33, 110 MHz | Cortex-M23, 32 MHz |
| Arbitration | round robin | fixed priority, CPU first |
| SRAM | 256 KiB: banks of 192 KiB and 64 KiB | one bank of 16 KiB |
| Isolation | PSA level 2: TrustZone-M and secure MPU | PSA level 3, all peripherals in the secure world |
| Peripherals used | 6 of 73: 4 timers, a DMA engine, a DMA multiplexer | 5 of 29: 2 timers, a DMA engine, configurable logic, an event system |

On the ST board, TF-M keeps its own data in the 64 KiB bank, which the spy cannot observe, but places the trusted application's data in the 192 KiB bank by default, which the spy's DMA engine shares. On the SAM board at PSA level 3, the peripherals belong to the secure world, and the spy reaches them through a third-party trusted application that offers access to them, a deployment the TrustZone-M threat model allows. Its single bank holds both worlds' data, and its arbiter serves the processor first, so a probe meets contention whenever the victim uses the bank. The gadget networks differ because the peripherals do: an ST DMA channel always repeats one fixed transfer, so each gadget needs its own channel, while a SAM channel can chain differently configured transfers, and the SAM's configurable logic supplies the AND and OR gates of the read-secret gadget.

<Quiz id="q5" />

## How common the channel is {#reach}

Before the full attack, the authors checked how widespread the effect is with a covert channel, in which a cooperating sender deliberately encodes a value. A small trojan in the victim's domain was the sender. The spy started a DMA transfer of $N$ bytes from the shared bank and a timer, called the trojan, which made a number of memory accesses that depended on the 8-bit value it sent, and read how long the transfer took; each contention added a delay. The channel worked on all 11 microcontrollers they tried, from five manufacturers and five instruction-set families (Armv6-M, Armv7-M, Armv8-M, PIC and RISC-V), under both arbitration policies, with a measured capacity of 6.16 bits per 8-bit transmission on ten of them and 6.19 on the eleventh. One was the GigaDevice GD32VF103, an RV32IMAC part with PMP and a round-robin bus at 108 MHz, so the effect is not specific to Arm, although the full PIN attack ran only on the two Armv8-M boards. The capacity describes the covert channel; the PIN attack's result is its success in every run.

The systematisation of Cortex-M security by Tan and colleagues (USENIX WOOT, 2024) lists the bus channel among the vendor-independent microarchitectural weaknesses of Cortex-M systems, beside power analysis and data remanence, and records disabling DMA and random delays as the mitigations BUSted recommends.

> [!DEEPER] Going deeper
>
> **Who owns the bug.** The authors reported the attack to the Trusted Firmware security team, STMicroelectronics and Arm. The Trusted Firmware team agreed that the exploit works and placed the flaw in the platform's microarchitecture and the victim partition, with TF-M only the framework of the demonstration; the authors agreed. ST's product security team pointed to Arm's TrustZone-M, a view the authors did not necessarily share. Arm acknowledged the attack and published a statement on timing side channels in TrustZone-M systems. A contention channel falls between the protection model of the instruction set and the integration of the chip, so a defence has to say which layer it covers.
>
> **The same interface on an open RISC-V core.** Ibex, an open RISC-V core, talks to memory with a request and a grant: the core raises a request, and the memory side raises the grant as soon as it can accept the request, in the same cycle or any number of cycles later, and returns the response (rvalid) one or more cycles after the grant, so a load or store stalls until its response arrives. On an Ibex system whose data memory is shared with a DMA engine, contention would appear as a late grant to the core and as a longer transfer on the DMA side, the quantity BUSted's spy measures. This is a reading of the documented interface; no published attack on Ibex exists. For the defender, an open core is easier to analyse, because its documentation lists the stall cycles of each instruction class.

## Closing the channel at the bus {#defences}

A defence must make the spy's probe latency independent of the victim's accesses, or remove one of the ingredients. BUSted's authors discuss five:

- **Separate banks.** They call this the most effective countermeasure: when sensitive and untrusted domains never share a bank, no arbitration happens between them. Many microcontrollers have only one bank, like the SAM board, and code copied from flash into SRAM to run faster brings instruction fetches into the shared bank. [Partitioning memories and buses](/mcu-timing-countermeasures#partitioning) treats this defence and its variants.
- **Disable DMA while the victim runs.** This removes the spy's initiator, as [Mind the Gap](/defending-against-interrupt-attacks#counting) also advised for padded enclaves, at a cost to every peripheral that relies on DMA during that time.
- **Change the priorities.** On a programmable priority arbiter, putting the DMA engine above the processor is meant to ensure that the DMA engine never waits. The cost is that the attacker's DMA engine can starve the processor, a denial of service.
- **Random delays** at the switch between domains make the victim's start cycle unpredictable, so the template no longer lines up. Many microcontrollers have no random-number generator to drive them; [jitter](/mcu-timing-countermeasures#jitter) is treated in the next chapter.
- **Remove the secret-dependent code**, by hand or in the compiler, so that the victim's memory accesses happen in the same cycles whatever the secret. This takes effort and depends on the microarchitecture, because cycle counts differ between cores.

A further policy comes from shared memory controllers in larger processors: **time-division multiplexing** (TDM). Time is cut into slots of one quantum, owned in turn by the processor and the DMA engine, and an initiator may start a transfer only at the beginning of its own slot, even when the other owner's slot is idle. Wang, Ferraiuolo and Suh (IEEE HPCA, 2014) applied this temporal partitioning to a memory controller shared by security domains. The program runs the toy victim under four policies, and once more with a branchless victim that computes `var = (s == 1)` with a [conditional select](/constant-time-programming#select) and stores it in the same cycle on both paths. Beside the probe results it prints the victim's run time with no probe running:

```python title="defences.py"
"""The toy victim under four arbitration policies, and with a branchless victim."""
from busmodel import IF_PATH, ELSE_PATH, bank_cycles, probe, run_time

SELECT = [("cmp", 1), ("sel", 1), ("str", 1), ("nop", 1)]       # var = (s == 1) without a branch
cases = [("round robin", "rr", IF_PATH, ELSE_PATH), ("CPU first", "cpu-first", IF_PATH, ELSE_PATH),
         ("DMA first", "dma-first", IF_PATH, ELSE_PATH), ("TDM", "tdm", IF_PATH, ELSE_PATH),
         ("branchless", "rr", SELECT, SELECT)]
for name, policy, a, b in cases:
    ra = [probe(bank_cycles(a), p, policy) for p in range(8)]
    rb = [probe(bank_cycles(b), p, policy) for p in range(8)]
    leak = [p for p in range(8) if ra[p] != rb[p]]
    gap = max(abs(x - y) for x, y in zip(ra, rb))
    print(f"{name:11}  leaking cycles {leak}, largest gap {gap}, "
          f"victim run time {run_time(a, policy)} and {run_time(b, policy)}")
print("TDM, probe latency by cycle 0-7:", [probe([], p, "tdm") for p in range(8)])
```

```text id="defences-out"
round robin  leaking cycles [3, 4, 5, 6], largest gap 2, victim run time 7 and 7
CPU first    leaking cycles [3, 4, 5, 6], largest gap 2, victim run time 7 and 7
DMA first    leaking cycles [4, 6], largest gap 1, victim run time 7 and 7
TDM          leaking cycles [], largest gap 0, victim run time 8 and 10
branchless   leaking cycles [], largest gap 0, victim run time 4 and 4
TDM, probe latency by cycle 0-7: [6, 5, 4, 7, 6, 5, 4, 7]
```

The output reads as follows.

- **Round robin and CPU first** leak in cycles 3 to 6, with a largest gap of 2 cycles between the paths.
- **DMA first** closes the tie cycles and leaves cycles 4 and 6 with a gap of 1 cycle, because a probe that arrives one cycle after a store still finds the bank held. In the model a granted transfer cannot be cut short; the paper's argument that DMA priority removes the contention assumes that the DMA engine never waits at all. In the tie cycle the victim's store now waits 2 cycles instead: with a probe in cycle 3 the if path takes 9 cycles and the else path 7, so a spy that times the whole call can see the difference.
- **TDM** leaves no leaking cycle. The probe latency depends only on where the probe falls in the slot pattern, from 4 to 7 cycles with a period of 4, and it is the same for both secrets. This is the defining property of the defence: what one initiator observes depends only on its own requests.
- **The branchless victim** leaks in no cycle even under plain round robin.

![A strip of TDM slots on a cycle axis from 0 to 12, alternating CPU slot and DMA slot, each 2 cycles wide. Row s = 1: the store asked in cycle 3 waits for the CPU slot at 4, and the run ends in cycle 8. Row s = 0: the store asked in cycle 5 waits for the CPU slot at 8, and the run ends in cycle 10. A probe asked in cycle 3 is drawn in both rows: it waits for the DMA slot at 6 and takes 7 cycles in both, the same for both secrets.](figures/tdm.svg)

*Figure 5. TDM arbitration on the toy victim. The probe's latency no longer depends on the secret, but the victim's own run time now depends on where its store falls in the slot pattern.*

TDM has costs that the output shows. The spy's uncontended latency rises from 4 cycles to an average of 5.5 over the four slot positions, and each initiator can use at most half of the bank's cycles even when the other is idle. The victim's own run time now depends on where its store falls in the slot pattern: 8 cycles on the if path and 10 on the else path, although both took 7 before. TDM stops the spy from reading the victim's accesses through its own probes, but a spy that times the call from start to end sees the difference, so the victim's code must still be balanced with respect to the slots. Partitioning, by bank or by time, and balanced code complement each other.

**Protection units on the same path.** Target-side protection units such as the IOPMP sit on the path of every DMA transaction too, and the implementation measured in the [IOPMP chapter](/iopmp-protection-for-bus-initiators#cost) adds a latency that depends on which memory domain holds the matching rule. Such a delay could in principle be observed the way contention is, although no published work has measured whether it leaks. Access control for DMA is a separate problem: an IOPMP or an [IOMMU](/dma-attacks-and-iommus#mcu) decides whether a transfer may happen, and BUSted's spy reads only memory it owns.

**Evaluating a defence.** The check is the profiling phase itself: probe every cycle of every path and compare. A defence passes when no row survives pruning, as for TDM and the branchless victim above, and the evaluation must also time the victim from start to end, as the TDM case shows.

<Quiz id="q6" />

<Quiz id="q7" />

## Where the model stops {#limits}

The model has one bank, two initiators and fixed instruction timings, and every latency it prints is simulated under those assumptions. Real buses add pipelined address and data phases, bursts, wait states and matrices with several layers, and the instruction timings of commercial microcontrollers are often undocumented, which is why BUSted's authors mapped the victim binary to cycles by hand. Their scenario was deliberately hard for the attacker: a single run, a single core and no preemption. Relaxing any one of these helps the attacker. A victim that reuses its secret, such as software cryptography, allows many traces and a simpler gadget network. A victim that can be interrupted can be stepped one instruction at a time, with a record gadget launched in each step, as in [single-stepping](/single-stepping-enclaves-and-mcus#stepping-loop). On a dual-core part such as the PSoC 64, the spy can run as software on the other core. The limits work the other way: gadgets perform only reads, writes, timing, comparisons and simple logic, and the network must be redesigned for each victim.

**Exercise.** A microcontroller has a round-robin bus with a quantum of 3 cycles, and a DMA probe reads the shared bank and then spends 2 cycles writing a timer register. The victim's only access to the bank is a store in cycle 10 on one path and in cycle 13 on the other, and the processor wins a tie at the start of the run. Which probe cycles separate the paths, and what latencies does the spy see in them?

> [!SOLUTION] Show solution
>
> 1. The uncontended latency is the quantum plus the write:
>
>    $$
>    L_0 = Q + W = 3 + 2 = 5.
>    $$
>
> 2. A probe in the store's own cycle loses the tie and waits a full quantum: $L = 3 + 5 = 8$. One and two cycles later it waits for the rest of the quantum: $L = 2 + 5 = 7$ and $L = 1 + 5 = 6$.
> 3. A probe that starts before the store is granted first and takes 5; the store waits instead. A probe that starts 3 or more cycles after the store finds the bank free and takes 5.
> 4. So probes in cycles 10, 11 and 12 read 8, 7 and 6 on the first path and 5 on the second, and probes in cycles 13, 14 and 15 read 5 on the first path and 8, 7 and 6 on the second. Six cycles separate the paths, and any one of them is enough.

The [next chapter](/mcu-timing-countermeasures) turns to the defences a small core offers against all the timing observers of this part, from Ibex's data-independent timing mode to partitioning, and matches each to the attacker it stops.

## Sources {#sources}

- Rodrigues, Oliveira and Pinto, "BUSted!!! Microarchitectural Side-Channel Attacks on the MCU Bus Interconnect", IEEE S&P 2024.
- Tan et al., "SoK: Where's the 'up'?! A Comprehensive (bottom-up) Study on the Security of Arm Cortex-M Systems", USENIX WOOT 2024.
- Wang, Ferraiuolo and Suh, "Timing Channel Protection for a Shared Memory Controller", IEEE HPCA 2014.
- Ibex documentation, Load-Store Unit and Pipeline Details.
