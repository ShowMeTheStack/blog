---
title: "What Hardware Security Is: Assets, Attack Surfaces and the Map of This Course"
slug: "what-is-hardware-security"
date: "2026-12-23"
updated: "2026-12-23"
description: "Hardware security studies attacks that work below the software, through the chip's logic, its shared machinery, its physics and its supply chain, and the hardware that defends against them. This chapter defines the assets, the attackers and seven classes of attack surface, and maps the course."
tags: [hardware-security, threat-landscape, side-channels, fault-injection, supply-chain, root-of-trust]
series: "hardware-security"
series_order: 1
teaches: [hws-hardware-security-scope, hws-asset-and-adversary, hws-attack-surface-taxonomy, hws-logical-vs-physical-attacks, hws-invasive-semi-non-invasive, hws-course-map]
mentions: [security-goals, principle-of-least-privilege]
prerequisites: [the-security-problem-and-program-threats, memory-and-io-around-the-processor]
merged_from: []
---

A program can have every bounds check in place, be compiled with every hardening option and run on a carefully configured operating system, and still lose its secret key. The key can leak through the time the processor takes, the current it draws or the field it radiates. It can be changed by a short dip in the supply voltage or by a memory bit that flips although nobody wrote to it. And the processor itself can contain a flaw that lets any user program write anywhere in memory. All of these attacks work below the software, and hardware security is the study of them and of the hardware that defends against them.

In 2004, Kocher, Lee, McGraw, Raghunathan and Ravi argued at the Design Automation Conference that designers often mistake security for the implementation of cryptographic algorithms and protocols, when it is a design metric in its own right, to be weighed throughout the design process together with cost, performance and power. The two decades since have confirmed it: attacks that began on the benches of smart-card laboratories now run as ordinary user programs on servers and phones.

This chapter sets up the course's vocabulary (assets, attackers, seven classes of attack surface, levels of physical access and the hardware root of trust) and ends with a timeline and a map of the course.

**Prerequisites:** [The security problem](/the-security-problem-and-program-threats) for threats, attacks and the CIA goals, and [Memory and I/O around the processor](/memory-and-io-around-the-processor) for caches, interrupts and DMA.

## Why hardware is different {#why-different}

Three properties make hardware a security problem of its own.

**Hardware is shared.** Two programs that the operating system keeps apart still share cores, caches, branch predictors, the memory bus and the power supply. Software isolation stops one program's instructions from reading the other's memory, but both still leave traces in the machinery they share, and a program that measures that machinery learns something about the other. Every microarchitectural side channel in this course starts here.

**Hardware is hard to change after it ships.** A bug in a library is fixed with a new release, while a wrong connection in a processor is present in every chip already made. Yet the common statement that hardware cannot be patched is too strong, since several layers of a modern chip can be updated in the field:

- **Microcode.** Many complex processors, x86 processors in particular, run some instructions as sequences of internal operations stored in updatable microcode. An update can change what an instruction does or add a new control. After the Spectre and Meltdown attacks (described [below](#transient)) became public in 2018, x86 vendors shipped microcode that added new controls, such as a barrier (IBPB), triggered by writing a control register, that stops branch predictions learned before it from steering indirect jumps after it. A later family of leaks, microarchitectural data sampling, let a program read stale data left in small internal buffers of the core. Its fix combines a microcode update with an old instruction, `VERW`: after the update, executing `VERW` also clears those buffers, and the operating system executes it on every return to user mode.
- **Firmware and configuration.** Boot code, security monitors and controller firmware can be replaced if the boot chain accepts the new image, and new boot code can set protection registers, debug settings and unblown fuses differently.
- **Software workarounds.** Compilers and operating systems can avoid a faulty instruction, insert fences or clear state on every context switch, at a cost in performance.

No update reaches the logic and wires of the datapath, the physics of the transistors, the code in mask ROM or fuses already blown. A flaw there is handled by switching the feature off, by a costly workaround, or by a new chip. [GhostWrite](/hardware-vulnerability-classes-and-cwe#ghostwrite), disclosed in August 2024, is an example. On two RISC-V processors from T-Head, some vector store instructions wrote to physical memory directly, bypassing virtual memory, so any unprivileged program could write anywhere. The only mitigation its finders could offer was to disable the vector extension.

**Hardware leaks through physics.** A processor computes with transistors that switch, and switching draws current, takes time and radiates. If what switches depends on a secret, then the current, the time and the field depend on it too. An attacker who can measure any of them learns about the secret, even though every instruction produced the architecturally correct result.

> [!IMPORTANT] A side channel is not a bug
> A side channel exists in a correct implementation of a correct specification. An instruction-set specification traditionally says what result each instruction produces and says nothing about how long it takes or how much power it draws. A cache that makes the second access to a line faster than the first is doing what it was designed to do. Closing a side channel therefore means adding a requirement the specification did not have, for example that a piece of code takes the same time for every key, and then building hardware or software that meets it. Recent instruction sets add such requirements for chosen instructions: RISC-V's Zkt extension and Arm's DIT promise that their latency does not depend on the data.

> [!DEFINITION] Hardware security
> Hardware security studies attacks that exploit hardware, through its architecture (the behaviour the instruction set promises), its microarchitecture (how one design implements that behaviour), its physical implementation (transistors, wires and package) or its manufacture. It also studies the hardware mechanisms that protect software and data, such as memory protection, trusted execution environments, secure boot and cryptographic engines.

Hardware is thus a target (a design copied, a chip counterfeited), a means of attack (a shared cache used as an instrument, DRAM cells disturbing their neighbours) and the foundation of the system's defences, the [root of trust](#root-of-trust).

<Quiz id="q1" />

## Assets and adversaries {#assets}

Security analysis starts from what is worth protecting. In hardware the usual assets are these.

- **Keys and other secrets**: a device's private key, a disk-encryption key held in memory, a PIN compared inside a secure element.
- **Code and data**: firmware that a vendor wants to keep private or unmodified, and user data in memory or flash.
- **Control of the machine**: the right to run code at the highest privilege, to change protection registers or to choose the next boot stage.
- **Availability**: the device keeps working, and no tenant can monopolise a shared resource.
- **The design itself**: the netlist and layout, which can be copied, overproduced by a contract manufacturer or modified by an untrusted foundry.

Each asset needs one or more security properties. The [CIA goals](/the-security-problem-and-program-threats#breach-types) apply directly: **confidentiality** (the key cannot be read), **integrity** (a protection register or a memory word cannot be changed without permission) and **availability** (the device cannot be stopped or slowed at will). Hardware adds two properties that appear throughout the course.

- **Authenticity**: a component or piece of code is what it claims to be. A boot ROM checks that the next stage carries the vendor's signature, and a buyer wants to know that a chip is genuine.
- **Freshness**: data is the current version and not an older copy. An attacker who keeps an old firmware image, validly signed but with a known bug, and installs it later breaks freshness without breaking authenticity. Anti-rollback counters and the integrity trees of memory encryption exist for this property.

**A small example.** Consider a smart door lock built around a microcontroller. It holds an AES key shared with the owner's phone, firmware that checks each command before driving the motor, and a firmware version number. The table lists each asset, the property it needs and an attack that breaks it.

| Asset | Property | Attack that breaks it |
|---|---|---|
| AES key | confidentiality | power analysis of AES recovers it |
| command check | integrity | a voltage glitch skips the check |
| firmware image | authenticity | new firmware via an open debug port |
| firmware version | freshness | an old signed image is reinstalled |
| the lock's operation | availability | faulty input keeps it resetting |

**Adversaries.** An adversary is described by a goal (which property of which asset it wants to break) and by its capabilities: what it can run, what it can observe and what it can touch. The capabilities depend mostly on where the attacker is.

- A **remote** attacker reaches the device only over a network. It can send inputs and time the responses.
- A **local** attacker runs its own code on the same machine: an unprivileged process, a virtual machine on the same host, script in a web page, or, in the model that trusted execution environments assume, a malicious operating system or hypervisor.
- A **physical** attacker holds the device or is next to it. It can measure power, change the supply voltage, probe the board and open the package.

Skill and money matter as much as position. In 1991, Abraham, Dolan, Double and Stevens of IBM grouped attackers into three classes that evaluators still quote (IBM Systems Journal): Class I, clever outsiders with moderate equipment who exploit existing weaknesses; Class II, knowledgeable insiders with specialised training and sophisticated tools; and Class III, funded organisations with teams of specialists and the most advanced equipment. The class a design must resist belongs in its threat model, which [the next chapter](/threat-models-and-the-tcb#parts) treats in full.

**Problem.** Which property does each incident break? (A) After a reboot, an attacker reads a disk-encryption key from the memory modules of a laptop. (B) A glitch makes a microcontroller run a firmware image whose signature check failed. (C) A tenant floods the shared memory bus so that a real-time task on another core misses its deadlines. (D) A broker sells used chips, relabelled as new parts of a faster grade.

> [!SOLUTION] Show solution
>
> 1. A: the key is read and not changed, so confidentiality is broken.
> 2. B: the code that runs is not the code the vendor signed, so authenticity of the firmware is broken; the attack works by breaking the integrity of the signature check.
> 3. C: nothing is read or changed, but the task cannot get the service it needs, so availability is broken.
> 4. D: the part is not what its label claims, so authenticity is broken. The asset here is the buyer's trust in the part, and the attacker never touches the design itself.

<Quiz id="q2" />

## A taxonomy of attack surfaces {#taxonomy}

An attack surface is the set of places where an attacker can interact with a system. Figure 1 marks them on a simple system-on-chip. This course sorts hardware attacks into seven classes, each introduced below with one published example.

![A system-on-chip drawn as a package containing a CPU core with PMP and MMU, caches and predictors, an on-chip bus, DMA and crypto engines, a boot ROM with key fuses, a debug module and a DRAM controller. Power and clock pins sit on the right edge of the package, debug pins on its bottom edge, and DRAM outside it on a memory bus. Lettered markers place the attack classes: A logic bugs and misconfiguration and C transient execution at the core; B microarchitectural channels at the caches and predictors; D physical side channels at the power pin; E fault injection at the power and clock pins and at the DRAM; F supply chain on the whole package; G debug interfaces at the debug pins; H bus probing and cold boot at the DRAM.](figures/soc-attack-surface.svg)

*Figure 1. Where each class of attack meets a system-on-chip. Bus probing and cold boot (H) read memory directly; Part XIV treats them with memory encryption.*

### Logic bugs and misconfiguration {#logic-bugs}

The hardware does not do what its specification says, or it does exactly what a wrong configuration told it to do. GhostWrite, described above, is a design bug: an unprivileged instruction ignored the address translation that the architecture requires. Misconfiguration is at least as common. RISC-V [physical memory protection](/riscv-pmp) (PMP) lets machine-mode boot code give user code access to chosen address ranges. If the boot code describes a power-of-two region rounded up past the end of a user buffer into the firmware's key store, user code reads the keys with ordinary loads. Every hardware check works correctly, and the fault lies in [the policy it was given](/threat-models-and-the-tcb#pmp). Both kinds of flaw need only ordinary instructions, and they are found by verification, review and fuzzing ([hardware vulnerability classes](/hardware-vulnerability-classes-and-cwe#hardfails) and Part XVI).

### Microarchitectural side channels {#micro-channels}

Shared microarchitectural state depends on a secret, and an attacker measures it through timing. Yarom and Falkner's Flush+Reload attack (USENIX Security 2014) is the standard example. When attacker and victim map the same physical page, such as a shared library, the attacker flushes one line of it from the cache, waits, and times a reload. A fast reload means the victim used the line in the meantime. Applied to an older GnuPG, whose RSA code path depended on the bits of the secret exponent, the attack recovered on average 96.7% of the bits of the secret key from a single signing or decryption, between processes and between virtual machines. It works through the last-level cache, so attacker and victim need not share a core. Defences are code whose memory accesses do not depend on secrets, less sharing, and partitioned or randomised caches (Parts VIII and IX).

### Transient execution {#transient}

Processors predict the outcome of branches and execute ahead before the prediction is checked. Wrong-path instructions leave no architectural result, but their effects on the cache remain. In the [bounds-check bypass attack](/spectre-bounds-check-bypass#gadget) of Kocher and colleagues (Spectre, IEEE S&P 2019), the attacker trains the branch predictor so that the victim's check `if (x < size)` is predicted true for an out-of-range `x`. The victim then reads a secret byte outside the array during the wrong-path execution and uses it as an index into a second array. One line of that array is now in the cache, and Flush+Reload reveals which. Spectre is a transient-execution attack combined with a covert channel, here the cache. Meltdown (Lipp and colleagues, USENIX Security 2018) is closer to a design flaw: on affected processors, a user-mode load from kernel memory forwarded its data to later instructions before the permission check took effect. Both were made public on 3 January 2018. Fences, index masking, changes to operating systems and new hardware designs are the defences, each with a measurable cost (Part X).

### Physical side channels {#physical-channels}

The secret is read from power consumption, electromagnetic emanation or execution time measured from outside. Kocher, Jaffe and Jun's differential power analysis (CRYPTO 1999) records the power traces of many encryptions with known inputs. For each guess of one key byte, it predicts one bit of an intermediate value, splits the traces by that bit and compares the group averages; only the correct guess shows a peak. Averaging extracts a leak far smaller than the noise in one trace. Three years earlier, Kocher had shown that the time a private-key operation takes can reveal the key (CRYPTO 1996). Masking, hiding and constant-time code are the defences (Parts VIII and XII).

### Fault injection {#faults}

Instead of watching, the attacker disturbs the computation. A short dip in the supply voltage or a shortened clock cycle makes signals arrive at a flip-flop after the clock edge, so a wrong value is stored and an instruction can be skipped. Boneh, DeMillo and Lipton showed (EUROCRYPT 1997) that one faulty RSA signature computed with the Chinese remainder theorem, together with a correct signature of the same message, reveals a factor of the modulus, so one fault breaks the key. Faults also come from software. Kim and colleagues showed (ISCA 2014) that repeatedly activating one DRAM row flips bits in nearby rows, an effect now called Rowhammer. They induced errors in 110 of 129 memory modules from three major manufacturers, about 85%, with as few as 139,000 accesses. Plundervolt (Murdock and colleagues, IEEE S&P 2020) used a software interface for lowering the processor's voltage to fault computations inside Intel SGX enclaves. Redundant computation, sensors, error-correcting codes and better DRAM refresh are the defences (Part XIII).

### Supply chain {#supply-chain}

A chip passes through design teams, third-party IP, design tools, a foundry, test and distributors, and an attacker at any step can change or copy it. A hardware Trojan is a malicious change to a design, made of a trigger and a payload in the taxonomy of Tehranipoor and Koushanfar (IEEE Design & Test 2010). Its trigger is chosen to be rare, so functional tests are unlikely to activate it. Yang, Hicks, Dong, Austin and Sylvester showed how small such a change can be (A2, IEEE S&P 2016). Into the unused space of a finished OR1200 processor layout, which they then fabricated, they added a capacitor that slowly takes charge from a wire as it toggles. Only a long, unlikely sequence of toggles charges it fully, and then it forces the processor's privilege bit to supervisor mode. Counterfeits are recycled, relabelled, overproduced or cloned parts sold as genuine. Logic locking, split manufacturing, chip identities derived from physically unclonable functions and provenance records are the defences (Part XV).

### Debug interfaces {#debug}

JTAG, Arm's SWD and the RISC-V debug module let a developer halt the core, read and write registers and memory, and program flash. Left open or weakly protected in a product, the same port gives a physical attacker full control. Skorobogatov and Woods (CHES 2012) reported an undocumented function in the JTAG logic of a family of Actel/Microsemi FPGAs that gave access to the protected configuration once a key was supplied; they extracted the key with a side-channel technique. Because the function was in silicon, no firmware update could remove it from chips already deployed. Life-cycle states that disable debug after manufacturing and authenticated debug are the defences (Part VI).

| Class | Attacker uses | Position |
|---|---|---|
| Logic bugs | ordinary instructions | local |
| Microarchitectural channels | timing of shared state | local |
| Transient execution | wrong-path effects | local |
| Physical side channels | power, EM, time | physical (time: also remote; power via energy counters: also local) |
| Fault injection | glitches, Rowhammer | physical or local |
| Supply chain | design or manufacture | insider |
| Debug interfaces | the debug port | physical |

Real attacks combine classes: Spectre needs a covert channel, usually the cache, to carry its result out, and a Rowhammer flip in a page table becomes a logical privilege escalation.

<Quiz id="q3" />

<Quiz id="q4" />

## Logical and physical attacks {#logical-vs-physical}

A **logical** attack interacts with the hardware only through its intended interfaces: instructions, system calls, network messages, or bus transactions from an initiator that is allowed to issue them. A **physical** attack interacts through physical quantities: it measures power, field or light, changes the supply voltage, clock or temperature, or touches the chip.

The distinction decides how an attack scales. A logical attack is a program: it can be copied to every machine, often runs remotely and leaves no physical trace. A physical attack needs each device in hand, but it is the realistic threat for devices that leave the owner's control, such as smart cards, cars and public sensors.

The boundary is blurred from both sides. Software can cause physical effects, as Rowhammer and Plundervolt show, and software can read physical quantities, such as execution time or the energy counters some processors expose. Execution time is a physical quantity, yet Brumley and Boneh measured it over a local network and extracted private keys from a web server (USENIX Security 2003). The more useful question about any attack is therefore [the position it needs](/threat-models-and-the-tcb#ladder). Figure 2 orders the positions from the least to the most access.

![A ladder of six rungs from bottom to top: remote, over a network; local unprivileged, user code on the machine; local privileged, a malicious operating system or hypervisor; physical non-invasive, package closed; semi-invasive, package open but no contact with the circuit; invasive, probing or editing the circuit. The bottom three rungs are shaded as logical attacks and the top three as physical attacks. An arrow on the left points up and says that more access is needed; an arrow on the right points down and says that one attack reaches more devices.](figures/access-ladder.svg)

*Figure 2. The positions an attacker may need, from remote to invasive. Higher rungs need more access and reach fewer devices at once.*

<Quiz id="q5" />

## Non-invasive, semi-invasive and invasive {#invasive}

Physical attacks are sorted further by what they do to the chip. The classification below follows Skorobogatov's 2005 report from the University of Cambridge. Skorobogatov also counts attacks through the chip's normal interface, software attacks, as non-invasive. This course uses the three classes only for physical attacks and calls attacks made purely from software logical.

- **Non-invasive** attacks leave the device physically unharmed: power and electromagnetic analysis with the package closed, timing, glitches on the supply or clock pins, and reading memory that keeps its data after power is removed. The equipment is modest, and once an attack is designed for one type of device, each further device costs little. The owner may also never notice that a key was taken.
- **Semi-invasive** attacks remove the package to reach the chip surface, but leave the passivation layer, the chip's protective top coating, intact and make no electrical contact with the circuit. Light, laser pulses, ultraviolet light, local heating and electromagnetic probes placed on the bare die belong here. Skorobogatov and Anderson named the class (CHES 2002) after inducing faults through a microscope with a camera flashgun bought second-hand for 30 US dollars and with a laser pointer costing 8 dollars; they could set or reset individual SRAM bits of a microcontroller.
- **Invasive** attacks open the package and work on the circuit itself: removing layers, placing probe needles on internal wires, cutting or adding connections with a focused ion beam, and reverse engineering the layout. They take hours or weeks in a specialised laboratory and leave clear evidence of tampering.

An invasive analysis of one sample often teaches enough to design a cheaper non-invasive attack on all the others.

**Cost bands.** The same report gives six protection levels, following the IBM classification, with the equipment an attack on each level needs. The budgets are in 2005 pounds sterling and indicate orders of magnitude only.

| Level | What an attack needs | Equipment |
|---|---|---|
| ZERO | no protection at all | none |
| LOW | soldering iron and a cheap oscilloscope | up to £1,000 |
| MODL | better tools, some knowledge (power analysis, glitches) | up to £3,000 |
| MOD | special tools and skills (Class II) | up to £30,000 |
| MODH | expensive equipment, a Class II team | up to £150,000 |
| HIGH | specialists, purpose-built equipment | over £1 million |

**Problem.** Classify each attack as non-invasive, semi-invasive or invasive, or say that it is not a physical attack at all. (A) An EM probe held above the closed package records the field during AES. (B) A laser pulse aimed at the opened chip flips one SRAM bit. (C) A focused ion beam cuts the wire that tells the chip a security fuse is blown. (D) Memory modules are cooled, moved to another machine and read. (E) A user program repeatedly reads two DRAM rows until a bit flips in a third.

> [!SOLUTION] Show solution
>
> 1. A: the package stays closed and the chip is not harmed, so the attack is non-invasive.
> 2. B: the package is opened but nothing touches the circuit, so the attack is semi-invasive.
> 3. C: the circuit is edited, so the attack is invasive.
> 4. D: the memory chips are handled but neither opened nor damaged, so this cold-boot attack is non-invasive. It needs physical possession of the machine.
> 5. E: this is Rowhammer from software. It needs no physical access, so it is a logical attack with a physical effect and lies outside this classification.

<Quiz id="q6" />

## Hardware as the root of trust {#root-of-trust}

Every software defence assumes something about the hardware below it. [Least privilege](/the-security-problem-and-program-threats#least-privilege) divides power among programs, but the processor's privilege modes and memory protection enforce the division. An encrypted disk assumes that the key in memory cannot be read. When an assumption fails, every layer above inherits the failure. Figure 3 lists the main assumptions and an attack class that breaks each.

![A stack of six assumptions, each a box on the left with an arrow to the attack that breaks it on the right. Instructions and privilege checks behave as specified: broken by logic bugs such as GhostWrite and by Meltdown. Memory holds what was written: broken by Rowhammer. Secrets in registers and caches cannot be observed: broken by side channels and transient execution. The first code to run is the intended code: broken by glitching the signature check and by open debug ports. Random numbers are unpredictable: broken by a failing random number generator. Keys in fuses stay inside the chip: broken by invasive probing.](figures/root-of-trust.svg)

*Figure 3. What software assumes about hardware, and an attack that breaks each assumption.*

A **root of trust** is a component whose correct behaviour the system assumes, because nothing below it can check it. Usually it is the boot ROM, the storage for the first keys and the signature check, and each later boot stage is checked by the one before it, back to this root. The root should therefore be small enough to verify, hard to replace, and explicit about which attacks it must survive: a boot ROM that verifies signatures correctly can still be glitched past its check, and a key in fuses that no software can read can still be probed by an invasive attacker. [Secure boot](/secure-boot-and-chains-of-trust) and [keys in hardware](/keys-in-hardware) build on this section.

<Quiz id="q7" />

## Landmarks from 1996 to 2024 {#timeline}

Figure 4 places the landmark results on a line; each has its own chapter later in the course.

![A vertical timeline with ten events: 1996 timing attacks (Kocher); 1997 the Bellcore fault attack on RSA; 1999 differential power analysis; 2002 optical fault injection; 2008 cold boot attacks; 2014 Flush+Reload; 2014 Rowhammer; 2018 Spectre and Meltdown disclosed; 2020 Plundervolt; 2024 GhostWrite. Orange dots mark the four attacks that need physical access, from 1997 to 2008, and blue dots the six that run from software.](figures/timeline.svg)

*Figure 4. Landmark results. Orange marks attacks that need physical access, blue marks attacks that run from software.*

- **1996**: timing attacks on RSA and Diffie-Hellman (Kocher, CRYPTO).
- **1997**: the Bellcore fault attack on RSA-CRT (Boneh, DeMillo and Lipton, EUROCRYPT).
- **1999**: differential power analysis (Kocher, Jaffe and Jun, CRYPTO).
- **2002**: optical fault injection and the semi-invasive class (Skorobogatov and Anderson, CHES).
- **2008**: cold boot attacks. Halderman and colleagues showed that DRAM keeps its contents for seconds after power is removed, longer when cooled, and read disk-encryption keys from it (USENIX Security).
- **2014**: Flush+Reload (Yarom and Falkner, USENIX Security) and Rowhammer (Kim and colleagues, ISCA).
- **2018**: Spectre and Meltdown, disclosed on 3 January; the papers appeared at USENIX Security 2018 and IEEE S&P 2019.
- **2020**: Plundervolt, faults from software-controlled undervolting (Murdock and colleagues, IEEE S&P).
- **2024**: GhostWrite, a design bug in shipped RISC-V processors; the paper describing how it was found appeared at ACM CCS 2025.

Two trends run through the list. The attacker's position moved down the ladder of Figure 2, from the laboratory bench to ordinary user code. And each class of attack was followed by a class of defence: constant-time code after timing attacks, masking after power analysis, redundancy after faults, memory encryption after cold boot, new hardware designs after Spectre.

## The map of this course {#course-map}

The course has sixteen parts. Figure 5 shows how they depend on each other.

![Sixteen boxes. Part I Foundations at the top feeds three boxes: IV RTL and tools on the left, II Microarchitecture in the middle and III Cryptography on the right. Under IV runs the isolation track: V Memory isolation, VI TEEs, boot and debug, VII Memory safety and CFI. Under II runs the timing track: VIII Side-channel basics, IX Cache attacks, X Transient execution, XI Interrupts and buses. Under III runs the physical track: XII Power and EM, XIII Fault injection, XIV Memory encryption, XV Supply chain, PUFs, TRNGs. All three tracks feed Part XVI Verification and research at the bottom.](figures/course-map.svg)

*Figure 5. The sixteen parts of the course and the order in which they build on each other.*

- **Foundations (I, II)**: [threat models](/threat-models-and-the-tcb), [the system-on-chip](/soc-anatomy-for-security), [the RISC-V security extensions](/riscv-security-extensions-map), Arm Cortex-M, and the microarchitecture attackers exploit.
- **Cryptography and tools (III, IV)**: AES and public-key operations as hardware sees them, cipher modes for memory, then RTL, simulation, synthesis cost and overhead measurement.
- **Isolation (V to VII)**: PMP, Smepmp, CHERI and IOPMP; trusted execution, secure boot, attestation and debug; memory safety and control-flow integrity.
- **Timing (VIII to XI)**: side-channel foundations, cache attacks, transient execution, interrupt and bus channels.
- **Physical (XII to XV)**: power and EM analysis, fault injection, memory encryption, Trojans, PUFs and random number generators.
- **Research practice (XVI)**: verification, threat modelling as an experiment, disclosure, and reading and writing papers.

Each part except the last ends with interview questions, shared by some adjacent parts. Every attack is studied on a simulation or a small design built in the chapter (Python models of caches and speculative cores, simulated power traces, RTL under Verilator), and no experiment targets a real product.

**What to read first.** The course links to other series instead of repeating them. Before Part II, read [cache mapping](/cache-mapping), [branch prediction](/branch-prediction) and [instruction-level parallelism](/instruction-level-parallelism). Before Part V, read [RISC-V privilege levels](/riscv-privilege-levels) and [RISC-V PMP](/riscv-pmp), and [protection and the access matrix](/protection-and-the-access-matrix). Before Part VII, read [how functions work in C](/how-do-functions-work-in-c) for the call stack. Before Part III, read [cryptography for operating systems](/cryptography-for-operating-systems), and before Part IV, [Verilog fundamentals](/verilog-fundamentals).

## A last exercise: placing an unfamiliar attack {#last-exercise}

This chapter's vocabulary should let you place any new result quickly; try it on an invented one.

**Problem.** A research team reports that on a certain microcontroller, user-mode code can make the internal supply voltage dip by switching on several peripherals at once. During the dip, a comparison inside machine-mode firmware sometimes gives the wrong answer, and the firmware then grants user mode access to a protected region. Classify the attack: its class, the attacker's position, where it sits on the invasiveness scale, which property it breaks, and which part of the course treats it.

> [!SOLUTION] Show solution
>
> 1. Class: the attack disturbs a computation, so it is fault injection.
> 2. Position: the attacker runs unprivileged code on the device and needs no physical access, so the attacker is local and unprivileged, the second rung of Figure 2.
> 3. Invasiveness: none applies. It is a logical attack with a physical effect, like Rowhammer and Plundervolt.
> 4. Property: the fault breaks the integrity of the firmware's comparison, and the result breaks the confidentiality and integrity of the protected region.
> 5. Part: XIII, with the chapters on [faults from software](/undervolting-and-dvfs-fault-attacks) and on [faults against isolation](/faults-against-pmp-and-isolation). A defender would look for redundant checks in the firmware and for a voltage monitor that resets the chip during the dip.

[The next chapter](/threat-models-and-the-tcb) turns these words into a tool: a threat model with assets, capabilities, trust assumptions and an explicit list of what is out of scope, and the trusted computing base that every guarantee depends on.

## Sources {#sources}

- Abraham, Dolan, Double and Stevens, "Transaction Security System", IBM Systems Journal, 1991.
- Boneh, DeMillo and Lipton, "On the Importance of Checking Cryptographic Protocols for Faults", EUROCRYPT 1997.
- Brumley and Boneh, "Remote Timing Attacks Are Practical", USENIX Security 2003.
- Halderman et al., "Lest We Remember: Cold Boot Attacks on Encryption Keys", USENIX Security 2008.
- Kim et al., "Flipping Bits in Memory Without Accessing Them: An Experimental Study of DRAM Disturbance Errors", ISCA 2014.
- Kocher, "Timing Attacks on Implementations of Diffie-Hellman, RSA, DSS, and Other Systems", CRYPTO 1996.
- Kocher, Jaffe and Jun, "Differential Power Analysis", CRYPTO 1999.
- Kocher, Lee, McGraw, Raghunathan and Ravi, "Security as a New Dimension in Embedded System Design", DAC 2004.
- Kocher et al., "Spectre Attacks: Exploiting Speculative Execution", IEEE S&P 2019.
- Lipp et al., "Meltdown: Reading Kernel Memory from User Space", USENIX Security 2018.
- Murdock et al., "Plundervolt: Software-based Fault Injection Attacks against Intel SGX", IEEE S&P 2020.
- Skorobogatov, "Semi-invasive attacks: A new approach to hardware security analysis", University of Cambridge technical report, 2005.
- Skorobogatov and Anderson, "Optical Fault Induction Attacks", CHES 2002.
- Skorobogatov and Woods, "Breakthrough Silicon Scanning Discovers Backdoor in Military Chip", CHES 2012.
- Tehranipoor and Koushanfar, "A Survey of Hardware Trojan Taxonomy and Detection", IEEE Design & Test of Computers, 2010.
- Thomas et al., "RISCover: Automatic Discovery of User-exploitable Architectural Security Vulnerabilities in Closed-Source RISC-V CPUs", ACM CCS 2025.
- Yang, Hicks, Dong, Austin and Sylvester, "A2: Analog Malicious Hardware", IEEE S&P 2016.
- Yarom and Falkner, "FLUSH+RELOAD: A High Resolution, Low Noise, L3 Cache Side-Channel Attack", USENIX Security 2014.
