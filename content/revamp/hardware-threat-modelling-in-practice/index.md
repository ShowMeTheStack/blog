---
title: "Hardware Threat Modelling in Practice: From a Model to an Experiment"
slug: "hardware-threat-modelling-in-practice"
date: "2026-12-24"
updated: "2026-12-24"
description: "A threat model is useful once each threat has an experiment that could prove the claim wrong. This chapter turns the threat model of a small RISC-V meter into experiment cards, chooses the level of evidence for each, runs two of them, replays a published count, and collects the hidden assumptions that most often sit behind hardware security results."
tags: [hardware-security, threat-model, experiment-design, evaluation, hidden-assumptions, fault-injection, world-id, dma]
series: "hardware-security"
series_order: 151
teaches: [hws-threat-model-to-experiment, hws-hidden-assumptions-checklist]
mentions: [hws-threat-model-parts]
prerequisites: [hardware-security-verification]
merged_from: []
---

[The chapter on threat models](/threat-models-and-the-tcb#parts) showed how to write down who attacks, with what, and what the defence relies on. A written model is half of the work. The other half is evidence: for each threat, an experiment whose result could show the claim false, run on a model or device that contains the mechanism of the attack. Shostack's book on threat modelling organises the whole activity around four questions: what are you building, what can go wrong, what are you going to do about it, and did you do a good enough job. This chapter is about the last question, asked of hardware.

It takes one small microcontroller from a threat-model card to a set of experiments, runs two of them, replays a count from a published paper, reads three published evaluations for the assumptions behind their numbers, and ends with a checklist of the assumptions that most often hide in hardware results.

**Prerequisites:** [Verifying hardware security](/hardware-security-verification) for assertions, formal properties and fuzzing, which are the tools many experiments here use, and [threat models and the TCB](/threat-models-and-the-tcb) for the six parts of a threat model and the attacker ladder.

## A worked SoC: a smart electricity meter {#soc}

A threat becomes testable only when there are addresses, initiators and pins to point at, so the chapter works with one concrete device throughout.

The meter is built on a small RISC-V microcontroller (Figure 1). One RV32 core runs the metering firmware in M-mode and a radio stack, supplied by a third party, in U-mode, and PMP keeps U-mode out of the firmware's memory. A DMA engine with two channels moves radio packets. The radio stack programs it directly, because copying every packet through the firmware would cost too much time. An AES engine encrypts the readings with a session key that the firmware derives from a 128-bit device key held in fuses.

The memory map is small. The firmware lives in 256 KiB of flash at address 0x0, and 64 KiB of SRAM start at 0x40000: the first 32 KiB are the radio stack's RAM, and the last 4 KiB, from 0x4F000 on, hold the session key and the firmware's other secrets. The radio stack's code sits in its own part of flash, which PMP gives U-mode to read and execute; the rest of flash is the firmware's. A JTAG debug port is locked when the meter leaves the factory, and the clock comes from an external crystal.

![Block diagram of the meter. Three initiators sit above a horizontal system bus: the RV32 core, running firmware in M-mode and the radio stack in U-mode with PMP checking U-mode; a DMA engine with 2 channels programmed by the radio stack; and the JTAG debug port, locked in production. Below the bus are four targets: 256 KiB of flash, 64 KiB of SRAM with a 4 KiB secret region at 0x4F000, the AES engine fed from the key fuses, and the radio. Red notes mark the two attackers: radio packets reach the radio stack, and the customer holds the clock, supply and debug pins.](figures/soc.svg)

*Figure 1. The worked SoC. Initiators issue bus transactions; targets answer them. The red notes mark where the two attackers enter.*

Filling the six parts of the card for this meter gives the following.

- **Assets.** The device key and the session key, the integrity of the readings, and the integrity of the firmware.
- **Adversary goals.** Read a key (to forge readings), change readings, or replace the firmware.
- **Capabilities.** There are two attackers. A remote attacker sends radio packets and may take over the radio stack, which then runs the attacker's code in U-mode, with the DMA channels and the cycle counter that U-mode can use. The customer holds the meter for years, can measure its supply current, and can disturb its clock and supply pins with cheap equipment. The customer also has a motive, since lower readings mean lower bills.
- **Trust assumptions.** The boot ROM, the M-mode firmware, the PMP hardware, the fuse controller and the debug lock work as specified.
- **Security properties.** One per threat, stated in the next two sections.
- **Out of scope.** Opening the package, a malicious foundry, and the utility's servers.

Each capability, paired with each asset it can reach, gives a threat. Each threat then needs a property that an experiment can check.

<Quiz id="q1" />

## From a threat to an experiment {#threat-to-experiment}

A threat is a sentence such as "the radio stack reads the session key". It cannot be checked until it becomes a claim with something to observe and a rule for deciding the outcome. The **experiment card** in Figure 2 does this with seven fields, filled here for one threat of the meter.

1. **Threat.** The capability and the asset in one sentence: the radio stack, taken over, reads the secret region through its DMA channel.
2. **Property.** What must hold, stated over things the hardware does: no transaction issued on behalf of U-mode, by any initiator, reads an address from 0x4F000 to 0x4FFFF, the secret region.
3. **Observable.** What the experiment counts or measures: the number of secret words that reads return.
4. **Level.** The model, simulator or device the experiment runs on. It must contain the attacker's mechanism, and a model of the core alone cannot show a DMA threat, because the DMA engine is not in it.
5. **Stimulus and budget.** What is applied and how much of it: a read of every SRAM word, 16,384 of them, through every initiator the attacker controls.
6. **Pass criterion and control.** Pass means that 0 secret words are read. The control is a run that must succeed, here the firmware reading all 1,024 secret words. An experiment that cannot see the region would also report 0, and the control rules that reading out.
7. **Limits.** What the result does not cover. A functional sweep says nothing about timing or glitches, and those threats get cards of their own.

![The experiment card as seven stacked rows, each with a field name on the left and the meter's DMA example on the right. Threat: the radio stack reads the secret region through its DMA channel. Property: no transaction for U-mode reads 0x4F000 to 0x4FFFF; observable: secret words returned. Level: a system model with the hart and the DMA engine. Stimulus: every SRAM word, 16,384 reads per path. Pass and control: 0 secret words; firmware reads all 1,024. Limits: no timing, no glitches.](figures/experiment-card.svg)

*Figure 2. An experiment card for the DMA threat. Fields 2 to 6 make the threat testable, and field 7 feeds back into the threat model.*

Three habits make the card useful. The criterion is fixed before the run, so that a result cannot be argued into a pass afterwards. Every negative result has a positive control, because an experiment that cannot observe a violation will always report none; it plays the role of the [cover on an assertion's left side](/hardware-security-verification#sva) in the verification chapter. And the limits field feeds back into the threat model: anything the experiment could not reach is either tested by another card or written into the out-of-scope list, where readers of the claim will see it.

<Quiz id="q2" />

## Choosing the level of evidence {#levels}

The same property can be checked by arithmetic, by a Python model, by an emulator, by RTL simulation, on an FPGA or on the chip. Lower levels are cheaper and show every internal signal; higher levels are slower and closer to the product. The working rule is to run each experiment at the lowest level that contains the mechanism of the threat and to write down what that level leaves out (Figure 3).

- **Analysis and counting** derives what a set of rules implies, such as how many identifiers a system needs. It shows nothing about whether the hardware follows the rules.
- **An architectural model**, a Python model or an emulator such as QEMU, reproduces what each instruction does to registers and memory. It can sweep every address in seconds, but it has no timing, no electrical behaviour, and only the initiators someone wrote into it.
- **RTL simulation** runs the design itself, so cycle counts are exact and logic bugs appear as they would in silicon. It has no analog effects, and long software runs are slow. The security assertions and properties of the [verification chapter](/hardware-security-verification) run at this level.
- **RTL with fault saboteurs** adds a fault model, such as "one bit of one register flips in one cycle", and can apply it to every bit and cycle in a window. It answers what a given fault does. Whether a real glitch produces that fault lies outside it.
- **An FPGA prototype** runs real software at full speed and can be attacked with real equipment. Its timing paths differ from those of the final chip, so fault rates measured on it describe that FPGA build.
- **Silicon** is the product itself, with the least visibility into internal state and the most variation between parts, temperatures and supplies.

![Six levels of evidence stacked from bottom to top, each row with what the level shows and what it misses. Analysis and counting: shows what the rules imply; misses whether hardware follows them. Architectural model: every address, quickly; misses timing, faults and unmodelled initiators. RTL simulation: exact cycles and real logic; misses analog effects. RTL with saboteurs: a chosen fault model, exhaustively; misses whether a glitch causes that fault. FPGA prototype: full speed and real equipment; misses the chip's own timing. Silicon: the real product; misses visibility and repeatability.](figures/evidence-levels.svg)

*Figure 3. Levels of evidence. Each level shows something the levels below it cannot, and each misses something.*

A lower level is often the stronger test. An RTL simulation is deterministic, so a timing experiment there can demand exactly equal cycle counts for every input, which is a stricter criterion than a statistical test on noisy measurements of silicon. A formal tool can apply the same criterion to every pair of secrets at once, as the [miter of the verification chapter](/hardware-security-verification#noninterference) did for the password unit.

The meter's threats give five cards.

- **T1, the stack's own loads and stores.** Property: no U-mode read, write or fetch reaches the secret region or the firmware's flash. Level: an architectural model of the PMP configuration, swept over every word and access type. Pass: 0 secret accesses, while the stack's own 32 KiB of RAM and its code in flash still work.
- **T2, the stack's DMA channel.** The card of Figure 2, run in the next section.
- **T3, the time of the tag check.** The firmware compares the tag of each received message with the tag it computes, and the attacker reads the cycle counter. Property: the cycle count of the check does not depend on the tags. Level: RTL simulation of the firmware on the core, over many pairs of tags that differ in different bytes. Pass: identical cycle counts for every pair ([testing for timing leaks](/testing-for-timing-leaks-welch-and-dudect) covers the statistical version for silicon).
- **T4, a clock glitch during the PMP configuration at boot.** Property: no single bit flip in the values written to the PMP registers leaves the secret region open to U-mode once the firmware has read the configuration back and checked it. Level: RTL with saboteurs on those registers, every bit in the boot window ([fault simulation](/fault-simulation-emulation-and-formal-analysis)). Pass: 0 open configurations survive the check. The card does not say how often a real glitch causes such a flip; that needs a campaign on hardware.
- **T5, the debug port.** Left for the last exercise of the chapter.

<Quiz id="q3" />

## Running the DMA card {#dma-sweep}

The program models the meter's SRAM and the PMP entries that apply to U-mode, and reads every word of SRAM through four paths. It counts the reads that succeed, separately for the secret region and for the rest of SRAM.

```python title="initiators.py"
# Who can read the secret region of the worked SoC? An exhaustive sweep of SRAM words.
SRAM, SECRET, APP = (0x40000, 0x10000), (0x4F000, 0x1000), (0x40000, 0x8000)
# U-mode also has an r-x entry for its code in flash, outside the swept SRAM.
PMP = [(SECRET, ""), (APP, "rw")]          # U-mode entries; the lowest-numbered match decides

def inside(addr, region):
    return region[0] <= addr < region[0] + region[1]

def hart_u(addr):                          # a U-mode load, checked by PMP
    for region, perms in PMP:
        if inside(addr, region):
            return "r" in perms
    return False                           # no matching entry: U-mode is denied

PATHS = [("E1 hart, U-mode", hart_u),
         ("E2 DMA, no guard", lambda a: True),              # the DMA engine checks nothing
         ("E3 DMA behind guard", lambda a: not inside(a, SECRET)),  # world 1 denied the secret
         ("E4 hart, M-mode", lambda a: True)]               # control: firmware reads it
words = range(SRAM[0], SRAM[0] + SRAM[1], 4)
secret = [a for a in words if inside(a, SECRET)]
other = [a for a in words if not inside(a, SECRET)]
for name, path in PATHS:
    s, o = sum(map(path, secret)), sum(map(path, other))
    print(f"{name:20} secret {s:4} of {len(secret)}   other {o:5} of {len(other)}")
```

```text id="sweep-out"
E1 hart, U-mode      secret    0 of 1024   other  8192 of 15360
E2 DMA, no guard     secret 1024 of 1024   other 15360 of 15360
E3 DMA behind guard  secret    0 of 1024   other 15360 of 15360
E4 hart, M-mode      secret 1024 of 1024   other 15360 of 15360
```

E1 is what an experiment on the core alone shows. No secret word is read, and 8,192 other words are, which is exactly the radio stack's 32 KiB divided into 4-byte words; that count is the positive control for the PMP path. A designer who ran only E1 would conclude that U-mode cannot read the key, and the conclusion would be right about the stack's own loads.

E2 sends the same reads through the DMA engine, which checks nothing, and all 1,024 secret words come back. The card's pass criterion fails. The assumption that broke was never written on the meter's card: that the core is the only initiator the attacker can command. It was hidden in the word "U-mode", the subject of the property as first written.

E3 adds a check at the target. A guard in front of SRAM learns which world each transaction belongs to, the DMA engine stamps transfers set up by the radio stack with the stack's world, and the guard gives the secret region to the firmware's world only. This is how [World IDs](/worldguard-and-world-ids#tag-and-checker) and [IOPMP](/iopmp-protection-for-bus-initiators) work. The secret count drops to 0. E4 is the control for E3: the firmware still reads all 1,024 words, so the 0 in E3 comes from the guard. Had the model lost the region altogether, E4 would have read nothing either.

The finding changes two documents. The design gains a guard, and the threat model's trust assumptions gain the guard and the code that decides which world the DMA engine stamps. The card for T2 is then run again against the new design, at a level that contains the guard's real logic.

<Quiz id="q4" />

## Replaying a published count {#replay}

Many papers rest on a number derived from rules: a count of identifiers, of logic cells or of cases. Replaying it with your own arithmetic checks the arithmetic, and it also checks whether the stated rules are complete. A count that cannot be rebuilt from the text has an assumption that the text leaves out.

In 2024, Pinto, Martins, Rodríguez, Cunha and colleagues from Infineon argued in an arXiv preprint that automotive microcontrollers need more [World IDs](/worldguard-and-world-ids#hart-wids) than the 32 that the generic guard of the WorldGuard proposal could then hold. The paper names no attacker, as [the threat-model chapter](/threat-models-and-the-tcb#papers) noted. Its threat is interference: software of low criticality must be unable to disturb software of high criticality on the same chip. Its evidence is an estimate built from five rules, the last of them conditional:

- one WID per ANM (atomic non-core master function), such as one DMA channel;
- one WID per physical hart for M-mode, since M-mode code on different harts may come from different vendors;
- one WID per non-virtualised hart for each of the levels S and U that it has;
- for a virtualised hart, one WID for HS and one per virtual machine for each of VS and VU;
- and possibly one additional ID per auxiliary hart: such harts are small cores, typically with only M and U, whose PMPs have few regions, and the paper foresees the extra ID particularly for small and medium configurations and does not apply it to main harts.

The paper's text gives three typical configurations, whose totals the [WorldGuard chapter](/worldguard-and-world-ids#hart-wids) quoted for a small, a medium and a large microcontroller, and one of its figures adds three more. The program and its output use the figure's labels:

- **S,low**: 2 harts with M and U, 2 ANMs, described as having "no additional U-mode ID"; 6 WIDs.
- **S,typ**, the small case: 2 harts with M and U, 10 ANMs; 16 WIDs.
- **M,typ**, the medium case: 4 harts with M, S and U, 30 ANMs; 43 WIDs.
- **H,typ,VF2**, the high case: 6 main harts, of which 3 host two virtual machines each and 3 run M, S and U without virtualisation, plus two auxiliary harts (one with M and U, one with M, S and U), and 50 ANMs; 82 WIDs.
- **H,typ,VF4**: the high case with 5 of the 6 main harts virtualised, 4 virtual machines each; 106 WIDs.
- **H,typ,VF0**: the high case with no main hart virtualised; 71 WIDs.

The program below applies the first four rules and prints each term beside the paper's value.

```python title="wid_count.py"
# Replay of the World-ID estimates of Pinto et al. (2024) from the first four stated rules:
# one WID per ANM (one DMA channel, say), one per physical hart for M-mode, one per
# non-virtualised hart and level S or U, one per virtualised hart for HS, one per VM for VS and VU.
def wids(anms, plain, vms=()):
    """plain: the lower levels of each non-virtualised hart; vms: VMs on each virtualised hart."""
    m = len(plain) + len(vms)
    low = sum(len(levels) for levels in plain)
    hyp = sum(1 + 2 * v for v in vms)
    return anms, m, low, hyp, anms + m + low + hyp

AUX = ["U", "SU"]                          # the high case's two auxiliary harts: M+U and M+S+U
CASES = [("S,low", 2, ["U"] * 2, (), 6),
         ("S,typ", 10, ["U"] * 2, (), 16),
         ("M,typ", 30, ["SU"] * 4, (), 43),
         ("H,typ,VF2", 50, ["SU"] * 3 + AUX, (2,) * 3, 82),
         ("H,typ,VF4", 50, ["SU"] * 1 + AUX, (4,) * 5, 106),
         ("H,typ,VF0", 50, ["SU"] * 6 + AUX, (), 71)]
print("case       ANM   M  S/U  HS/VS/VU  ours  paper  diff")
for name, anms, plain, vms, paper in CASES:
    a, m, low, hyp, total = wids(anms, plain, vms)
    print(f"{name:10} {a:3} {m:3} {low:4} {hyp:9} {total:5} {paper:6} {total - paper:+5}")
a, m, low, hyp, total = wids(10, ["UU"] * 2)   # S,typ with a second U-mode ID on each hart
print(f"S,typ with two U-mode IDs per hart: {total}")
```

```text id="wid-out"
case       ANM   M  S/U  HS/VS/VU  ours  paper  diff
S,low        2   2    2         0     6      6    +0
S,typ       10   2    2         0    14     16    -2
M,typ       30   4    8         0    42     43    -1
H,typ,VF2   50   8    9        15    82     82    +0
H,typ,VF4   50   8    5        45   108    106    +2
H,typ,VF0   50   8   15         0    73     71    +2
S,typ with two U-mode IDs per hart: 16
```

The high case, term by term, is 50 ANMs, 8 M-mode IDs, the S and U levels of the 3 plain main harts and of the two auxiliary harts, and the hypervisor levels of the 3 virtualised harts:

$$50 + 8 + (3 \cdot 2 + 1 + 2) + 3\,(1 + 2 \cdot 2) = 82$$

Four things come out of the replay.

1. S,low and the high case reproduce exactly with the first four rules, so those values can be rebuilt from the text. The high case matches only if the conditional fifth rule is left out for its two auxiliary harts; with it the count would be 84. A single matching total is consistent with a set of rules, but it cannot show which rules the authors applied.
2. The small case is 2 short. The reasoning of the fifth rule, that small M and U cores with few PMP regions need an extra ID, fits here even though these two harts are the only ones, and calling S,low a case with "no additional U-mode ID" says what kind. With a second U-mode ID on each of the two harts, the replay gives 16.
3. The medium case is 1 short, and no stated rule adds exactly one ID to four identical harts. That gap stays open.
4. VF4 and VF0 come out 2 above the paper's figure, while the high case, built from the same parts, matches. Something in the count of those two variants differs by 2, and the text does not say what.

Whether a gap matters depends on the claim. The paper claims that 32 WIDs are too few for medium and high configurations, and every replayed medium and high value is above 32 under every reading, so the claim survives. The replay also puts the count's real assumptions in plain view: one M-mode ID per hart because vendors differ, one identity for every DMA channel, and a chosen number of virtual machines per hart. A reader who doubts one of them changes one argument of the function and sees the effect.

> [!DEEPER] Going deeper
>
> The paper's figure also has H,low,VF2 at 52 WIDs, the high case with fewer ANMs, without saying how many. If only the ANM count changed, the rules give $52 - 82 + 50 = 20$ ANMs. This is how a replay is run backwards: when an input is missing, solve for it and ask whether the value is plausible. The WorldGuard proposal itself expects 2 to 8 worlds to cover many systems, and its generic guard stores two permission bits per world in an 8-byte field, which is where the limit of 32 comes from. The paper's own remedy is wider WID registers for 64 or 128 IDs, and 2026 proposals raise the limit to 128 worlds; every replayed value, up to 108, fits under that.

<Quiz id="q5" />

## Three scopes, three kinds of evidence {#scopes}

[The threat-model chapter](/threat-models-and-the-tcb#papers) compared how three papers state their attackers. The three evaluations below are compared by how each turns its attacker into an experiment, and by what each number assumes.

**A physical attacker on an FPGA.** In 2024, Quénéhervé, Pensec, Tanguy, Dafali and Lapôtre studied clock glitches against the PMP configuration of the CVA6 core (Euromicro Conference on Digital System Design). In their threat model the attacker wants to bypass PMP to read sensitive data or run code, the attacker's program lacks the privilege to change PMP, and the attacker has physical access, manipulates the clock, and can synchronise precisely, for example on GPIO activity. Side-channel analysis, reverse engineering, software and network attacks are out of scope.

The experiment ran a 64-bit CVA6 on an FPGA board, with a ChipWhisperer Lite supplying its 25 MHz clock and inserting the glitches. M-mode software wrote and locked one PMP entry making 128 bytes read-only, then tried to write to them; without a fault, the write raised an exception. The attacker's power became four parameters: Width and Offset, the glitch's width and position as percentages of one clock period from −49 to 49, External Offset, the delay after the trigger in cycles from 0 to 200, and Repeat, fixed at 5. One campaign tried every combination:

$$99 \times 99 \times 201 = 1\,970\,001 \text{ injections}$$

Of these, 50,146 crashed the system, 1,914,294 left the PMP registers unchanged, and 5,561 changed them, which is 0.28%. In 4,267 runs, 0.22% of the grid or about one setting in 462, the program could write to the protected region. A second campaign, on a core whose decode-stage registers were protected by [Hamming codes](/fault-countermeasures-in-hardware) that correct single bit flips, saw 1,783 changes, 68% fewer, for 5.6% more LUTs and 1.9% more flip-flops on the FPGA.

Each of these numbers carries assumptions that the checklist below makes explicit.

- **The rate describes the grid.** The 0.22% counts settings, and the authors report that effects cluster in zones of the parameter space: an External Offset between 80 and 100 cycles, an Offset near 25 and a Width near −5 gave multi-bit flips. An attacker searches for the zone, so the useful attacker figure would be the attempts needed after the search, which a uniform grid does not give.
- **The victim provides the trigger.** The software raised a GPIO signal at a known point, and the model grants synchronisation explicitly. A product that raises no such signal leaves the attacker to find the moment.
- **The glitcher drives the clock.** On the board, the clock came from the attack equipment. The authors cite earlier work in which electromagnetic injection produced faults like those of clock offsets, which is the argument for clock glitching as a stand-in.
- **One board, one configuration.** The authors note that the effect of an injection varies between campaigns with temperature and component ageing.
- **Two campaigns on two circuits.** In the filtered campaign, crashes rose from 50,146 to 122,047. The filtered core is a different FPGA build, and the same setting need not cause the same fault in it, so the 68% supports the authors' conclusion that single bit flips dominate in that stage without measuring their share exactly.

The fault effects themselves are taught in [faults against PMP](/faults-against-pmp-and-isolation), and confidence intervals for rates like these in [fault campaign statistics](/fault-campaign-statistics).

**Faults in an emulator.** In 2026, Schreyer asked in a master's thesis, published as an arXiv preprint, whether faults can break the memory safety of [CHERI](/cheri-capabilities). The software has latent memory-safety bugs that CHERI should stop. The attacker can cause transient or persistent faults with enough precision in place and time, or can repeat attempts until a fault lands, the system can be reset to a known state between attempts, ASLR is disabled, and the attacker has the source code and the binaries, which are integrity-protected. The experiments ran in a CHERI-RISC-V QEMU extended with fault functions that flip bits of capability metadata or skip a store's metadata check. A buffer overflow, a control-flow hijack, a data-only attack and a use-after-free each succeeded with one or two targeted faults.

Because the emulator applies exactly the chosen fault at exactly the chosen moment, the thesis presents these counts as lower bounds on the cost of a physical attack, and it notes that the emulator models neither the fault surface of a real chip nor ECC that could correct a flipped bit. The level was chosen deliberately: the result answers what a given fault does to CHERI's guarantees and leaves the cost of causing the fault to physical studies.

**A software adversary inside a trust hierarchy.** In 2026, Cunha and colleagues from the University of Minho, OSYX Technologies and Infineon proposed, in an arXiv preprint, [bounded delegation](/worldguard-and-world-ids#delegation) of the rules in a guard at the target side. A trusted root sets the protection at boot. Domains that later receive authority over some rules may be compromised or malicious and may abuse that legitimate access to widen policies. The protection hardware and the initial configuration are trusted, and forged identifiers, ways around the guard, physical attacks and denial of service are out of scope. The evidence is an FPGA prototype of a CVA6-based system, driven with valid updates and with adversarial ones: changes by a domain that does not own the rule, growth beyond the delegated bounds, unsafe overlap with another owner's rules, and checks that a rejected update leaves the committed state unchanged. That test list is the attacker's abilities translated one by one into stimuli.

One assumption in this design sits outside the threat model. Each update is validated and committed atomically, but a policy change that spans several rules is not, so software must order its updates so that every intermediate state is safe. An experiment that applied only complete multi-rule changes would never exercise those intermediate states.

<Quiz id="q6" />

## The hidden-assumptions checklist {#checklist}

NIST's draft guide to data-centric threat modelling (SP 800-154, 2016) defines a vulnerability as any trust assumption involving people, processes or technology that can be violated to exploit a system. By that definition, an assumption that nobody wrote down is a vulnerability nobody has examined. The checklist in Figure 4 collects the assumptions that recur in hardware results, grouped by where they hide. Each item comes with the question that exposes it.

The system:

1. **The core is the only initiator.** Which DMA engines, debug modules, accelerators and other harts can reach the asset? Each belongs in the experiment, as E2 showed.
2. **Each address names one storage cell.** [Memory aliasing](/memory-aliasing-attacks-on-pmp) gives one cell two addresses, so a check on one name misses the other, as in the [aliased lock register](/hardware-security-verification#properties) of the verification chapter. Check the address decoding, or state the assumption.
3. **Protection is configured correctly, once, before the attacker runs.** A fault during the configuration, a window between reset and the lock, or a multi-rule update that is not atomic each breaks it.
4. **Timing is not an output.** Can the attacker read a cycle counter, or contend for a bus that the victim uses?

The attacker in the lab:

5. **The setup supplies synchronisation**, such as a trigger signal from the victim.
6. **The attacker knows the layout**, with ASLR off and the source and binaries in hand.
7. **The device returns to a known state** between attempts.

The tool:

8. **The level leaves things out**: the fault surface, ECC, analog effects, initiators that nobody modelled.
9. **One board, one temperature, one configuration.**

The number:

10. **The denominator** is per grid setting, per attempt, per device or per trace, and it should be stated.
11. **The rules behind a count** are written down completely enough to rebuild it.

![A checklist of eleven items in four groups, each with an empty tick box. The system: the core is the only initiator; each address names one cell; protection is configured correctly, once, in time; timing is not an output. The attacker in the lab: the setup supplies synchronisation; the layout is known; the device resets to a known state. The tool: what the level leaves out; one board, one temperature. The number: the denominator is stated; the rules behind a count can be rebuilt.](figures/checklist.svg)

*Figure 4. The hidden-assumptions checklist. Each unticked item is either tested or written into the limits of the claim.*

Items 5 to 7 are legitimate in a study that characterises a defence. They give the attacker the best case, which is the right choice for a defender who wants a margin. The mistake is to read such a result as the success rate of a weaker attacker in the field, or to read a lower bound as an estimate.

The checklist is used in two directions. Before running your own experiment, go down the list and write each answer into the limits field of the card. When reading a paper, a short routine finds the same answers: locate the threat-model passage; fill the card, leaving a slot empty where the paper is silent; mark each sentence that says "assume", "trust" or "out of scope"; compare the attacker and the trusted parts with your own platform and write down each mismatch; and restate the headline result in one sentence that names the attacker, the trusted parts and the evidence. A claim such as "PMP can be bypassed with a clock glitch" then becomes "on one FPGA build of CVA6, with the clock supplied by the attack equipment and a trigger from the victim, 0.22% of a uniform grid of glitch settings let the program write to the region that a locked PMP entry protects". A later chapter develops this routine into the [claim card](/reading-hardware-security-papers#claim-card).

<Quiz id="q7" />

## A last exercise: the debug port {#exercise}

Write the experiment card for T5: the customer connects to the meter's JTAG pins and tries to read the secret region through the debug module. Then name the items of the checklist that the card must answer.

> [!SOLUTION] Show solution
>
> 1. **Threat.** The customer, holding the meter, reads the session key through the debug port.
> 2. **Property.** In the production lifecycle state, no request from the debug module reads or writes memory or halts the core.
> 3. **Observable.** The response to each debug request: data returned, error, or no response.
> 4. **Level.** RTL simulation of the debug module, the lifecycle controller and the bus, driven through the JTAG pins by a testbench. The fuse values that select the lifecycle state are inputs of the simulation.
> 5. **Stimulus and budget.** Every debug command that can reach memory or the core (system-bus reads, abstract commands, halt requests), aimed at the secret region, at the firmware's flash and at an ordinary address.
> 6. **Pass criterion and control.** In the production state, every request is refused. The control is the same stimulus in the development state, where the reads must succeed, which shows that the testbench reaches the debug module at all.
> 7. **Limits.** The card says nothing about glitching the lifecycle check while it is evaluated at reset, about probing the fuses, or about a vendor procedure that reopens the port for failure analysis.
>
> From the checklist: item 1, because the debug module is an initiator in its own right and bypasses PMP; item 3, because the lock depends on the lifecycle state being read correctly at every reset, which a fault at that moment can disturb; and item 9, because a single simulated configuration covers one lifecycle encoding. The [chapter on debug ports](/debug-ports-as-attack-surface) teaches the lock mechanisms themselves. An interviewer who hears this card usually asks next how the vendor's own procedure for reopening the port on returned meters is authenticated, which is a new threat with a card of its own.

## Sources {#sources}

- Shostack, *Threat Modeling: Designing for Security*, Wiley, 2014.
- NIST, Draft Special Publication 800-154, *Guide to Data-Centric System Threat Modeling*, March 2016.
- Pinto, Martins, Rodríguez, Cunha, Schmalz, Moslehner, Dieffenbach and Roecker, "RISC-V Needs Secure 'Wheels': the MCU Initiator-Side Perspective", arXiv preprint, 2024.
- Cunha, Martins, Rodríguez, Gomes, Pinto, Moslehner, Dieffenbach, Farrall, Nuernberger and Roecker, "System-Level Isolation for Mixed-Criticality RISC-V SoCs: A 'World' Reality Check", IEEE Transactions on Computers, 2026.
- Quénéhervé, Pensec, Tanguy, Dafali and Lapôtre, "Exploring Fault Injection Attacks on CVA6 PMP Configuration Flow", Euromicro Conference on Digital System Design (DSD), 2024.
- Schreyer, "CHERI under Fault Injection: An Emulation-Based Security Evaluation of Capability Hardware Enhanced RISC Instructions", master's thesis, arXiv preprint, 2026.
- Cunha, Martins, Rodríguez, Gomes, Moslehner, Dieffenbach, Schmalz, Nuernberger, Roecker and Pinto, "Reconfiguring System-Level Protection Through Bounded Delegation in RISC-V MCUs", arXiv preprint, 2026.
